// Shared by the ordinary memory owner and its ABI-compatible delivery freeze.
#include "halo2/detail/source_runtime_word_watch.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include <mutex>
#include <shared_mutex>
#include <limits>
#include <utility>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include <atomic>
#include <bit>
#if defined(__linux__)
#include <linux/membarrier.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
namespace halo2 {
struct SourceRuntimeWriteSerial::Counters {
    // One executor per bank can count without an RMW. Keep its identity
    // alive for the whole subscription, even after the original thread exits
    // and its TLS storage or thread id is reused by a different executor.
    struct Executor {};
    const std::shared_ptr<const Executor> executor;
    explicit Counters(const std::shared_ptr<const Executor> &identity):executor(identity) {}
    std::atomic<std::uint64_t> owner{0},shared{0};
};
namespace {
struct NativeWriteGuards {
    struct WriteEpoch {};
    std::shared_mutex mutex;
    std::map<const SourceRuntimeMemory *,std::map<const void *,SourceRuntimeWriteGuard>> banks;
    // Writes ending at or below a guard's bound cannot reach its protection.
    std::map<const SourceRuntimeMemory *,std::map<const void *,std::uint64_t>> guard_bounds;
    // One counter per bank replaces observers whose only effect is a serial.
    struct WriteSerial {
        std::shared_ptr<SourceRuntimeWriteSerial::Counters> count;
        std::size_t subscribers{},every_store_subscribers{};
    };
    std::map<const SourceRuntimeMemory *,WriteSerial> serials;
    std::map<const SourceRuntimeMemory *,std::map<const void *,SourceRuntimeWriteGuard>> observers;
    std::map<const SourceRuntimeMemory *,std::map<const void *,SourceRuntimeWriteGuard>> topology;
    std::map<const SourceRuntimeMemory *,std::map<const void *,SourceRuntimeWriteGuard>> topology_observers;
    // The world and an optional CPU bitmap owner can both guard this bank.
    // More owners use ordinary ordered writes. Held locks are released with
    // the lease before guard removal can destroy their backing state.
    using PhysicalLocks=std::array<std::unique_lock<std::mutex>,2>;
    struct PolicyState {
        const void *held{};
        std::size_t changes{};
        PhysicalLocks physical{};
        const SourceRuntimeNativeWriteLease *parent{};
    };
    std::map<const SourceRuntimeMemory *,PolicyState> policies;
    // A retained identity avoids wraparound and address-reuse ambiguity in
    // per-thread dispatch caches. Only successful write-policy changes retire
    // it; publication admission and topology-only policies do not change it.
    std::shared_ptr<const WriteEpoch> write_epoch=std::make_shared<WriteEpoch>();
    const bool reference_dispatch=[] {const auto *p=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");return p && *p;}();
    // Write dispatch borrows policy callbacks through a per-thread slot rather
    // than the shared mutex. Write-policy changes quiesce every active slot
    // while holding the unique mutex, as draining shared readers did before.
    struct alignas(64) DispatchSlot {
        using Counters=SourceRuntimeWriteSerial::Counters;
        std::atomic<bool> active{false};
        unsigned depth{};
        const std::shared_ptr<const Counters::Executor> executor;
        explicit DispatchSlot(bool expedited):
            executor(expedited?std::make_shared<Counters::Executor>():nullptr) {}
        bool owns(const Counters &serial) const noexcept {
            return executor && executor==serial.executor;
        }
    };
    std::mutex slot_mutex;
    std::vector<const DispatchSlot *> slots;
    // All dispatchers may use a compiler fence only when policy writers
    // can order every other thread with one process-wide barrier.
    const bool asymmetric_barrier=!reference_dispatch && [] {
#if defined(__linux__) && defined(__NR_membarrier)
        return syscall(__NR_membarrier,MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED,0,0)==0;
#else
        return false;
#endif
    }();
    std::atomic<bool> writer{false};
};
NativeWriteGuards &native_write_guards(){static NativeWriteGuards guards;return guards;}
thread_local NativeWriteGuards::DispatchSlot *write_executor_slot{};
struct DispatchSlotOwner {
    NativeWriteGuards &registry;
    NativeWriteGuards::DispatchSlot slot;
    explicit DispatchSlotOwner(NativeWriteGuards &owner):registry(owner),slot(owner.asymmetric_barrier) {
        std::lock_guard lock(registry.slot_mutex);registry.slots.push_back(&slot);
        if(slot.executor)write_executor_slot=&slot;
    }
    ~DispatchSlotOwner() {
        std::lock_guard lock(registry.slot_mutex);std::erase(registry.slots,&slot);
        write_executor_slot=nullptr;
    }
};
NativeWriteGuards::DispatchSlot &dispatch_slot(NativeWriteGuards &registry) {
    thread_local DispatchSlotOwner owner(registry);return owner.slot;
}
// A callback may be borrowing the slot or holding registry.mutex shared.
// Check before policy admission takes the mutex exclusively. The reference
// dispatcher has a depth even when it has no accelerated executor slot.
const NativeWriteGuards::DispatchSlot &idle_dispatch_slot(NativeWriteGuards &registry) {
    const auto &mine=dispatch_slot(registry);
    if(mine.depth)
        throw std::logic_error("Native write policy cannot change during its own write dispatch");
    return mine;
}
// Held with the unique registry mutex for every dispatch-visible change.
// New dispatchers see the writer flag and wait on the shared mutex instead.
struct WriteQuiescence {
    NativeWriteGuards &registry;
    explicit WriteQuiescence(NativeWriteGuards &owner):registry(owner) {
        const auto &mine=idle_dispatch_slot(registry);
        std::lock_guard lock(registry.slot_mutex);
        registry.writer.store(true,std::memory_order_seq_cst);
#if defined(__linux__) && defined(__NR_membarrier)
        // Mine is registered and idle. A foreign slot can start dispatch
        // between the flag store and this scan, even if it looks idle now.
        // Order *all* such stores before testing any active flag.
        if(registry.asymmetric_barrier && registry.slots.size()>1 &&
            syscall(__NR_membarrier,MEMBARRIER_CMD_PRIVATE_EXPEDITED,0,0)!=0)
            std::terminate();
#endif
        for(const auto *slot:registry.slots)
            if(slot!=&mine)while(slot->active.load(std::memory_order_seq_cst))std::this_thread::yield();
    }
    ~WriteQuiescence(){registry.writer.store(false,std::memory_order_seq_cst);}
};
void require_policy_change(const NativeWriteGuards &registry,const SourceRuntimeMemory &memory) {
    const auto policy=registry.policies.find(&memory);
    if(policy!=registry.policies.end() && policy->second.held)
        throw std::logic_error("Native publication cannot change source policies");
}
using PolicyMap=std::map<const SourceRuntimeMemory *,std::map<const void *,SourceRuntimeWriteGuard>>;
// Direct capture appends to a private pose journal. A different warm
// executor may only invoke its registered callback, just as an ordinary
// dispatch would. The token also rules out a replacement thread's TLS.
struct RegisteredJournal {
    std::shared_ptr<const SourceRuntimeWriteSerial::Counters::Executor> executor;
    detail::SourceRuntimeExcludedWrites journal;
    void operator()(std::uint32_t address,std::size_t size) const {journal(address,size);}
};
const detail::SourceRuntimeExcludedWrites *local_journal(
        const SourceRuntimeWriteGuard &observer,const NativeWriteGuards::DispatchSlot &slot) noexcept {
    if(const auto *record=observer.target<RegisteredJournal>())
        return record->executor==slot.executor?&record->journal:nullptr;
    return observer.target<detail::SourceRuntimeExcludedWrites>();
}
bool write_policy(PolicyMap NativeWriteGuards::*member) {
    return member==&NativeWriteGuards::banks || member==&NativeWriteGuards::observers;
}
void install_policy(PolicyMap NativeWriteGuards::*member,const SourceRuntimeMemory &memory,const void *owner,
    SourceRuntimeWriteGuard &argument,const char *missing,const char *duplicate,std::uint64_t bound=0) {
    auto &registry=native_write_guards();
    idle_dispatch_slot(registry);
    SourceRuntimePolicyChange admission(memory);
    SourceRuntimeWriteGuard incoming;incoming.swap(argument);
    if(!owner || !incoming)throw std::invalid_argument(missing);
    const auto epoch=write_policy(member)?std::make_shared<NativeWriteGuards::WriteEpoch>():nullptr;
    if(member==&NativeWriteGuards::observers && registry.asymmetric_barrier)
        if(auto *journal=incoming.target<detail::SourceRuntimeExcludedWrites>())
            incoming=RegisteredJournal{dispatch_slot(registry).executor,std::move(*journal)};
    {
        std::unique_lock lock(registry.mutex);
        WriteQuiescence quiescent(registry);
        // try_emplace leaves incoming untouched on duplicate. A rejected or
        // unconsumed capture retires after unlocking, before admission ends.
        if(!(registry.*member)[&memory].try_emplace(owner,std::move(incoming)).second)
            throw std::logic_error(duplicate);
        if(member==&NativeWriteGuards::banks && bound)
            try{registry.guard_bounds[&memory][owner]=bound;}
            catch(...){auto &bank=registry.banks[&memory];bank.erase(owner);if(bank.empty())registry.banks.erase(&memory);throw;}
        if(epoch)registry.write_epoch=epoch;
    }
}
void remove_policy(PolicyMap NativeWriteGuards::*member,const SourceRuntimeMemory &memory,const void *owner) {
    auto &registry=native_write_guards();
    idle_dispatch_slot(registry);
    SourceRuntimePolicyChange admission(memory);
    const auto epoch=write_policy(member)?std::make_shared<NativeWriteGuards::WriteEpoch>():nullptr;
    std::map<const void *,SourceRuntimeWriteGuard>::node_type retired;
    {
        std::unique_lock lock(registry.mutex);
        WriteQuiescence quiescent(registry);
        auto &policies=registry.*member;
        const auto bank=policies.find(&memory);if(bank==policies.end())return;
        retired=bank->second.extract(owner);
        if(bank->second.empty())policies.erase(bank);
        if(member==&NativeWriteGuards::banks)
            if(const auto bounds=registry.guard_bounds.find(&memory);bounds!=registry.guard_bounds.end()) {
                bounds->second.erase(owner);if(bounds->second.empty())registry.guard_bounds.erase(bounds);
            }
        if(epoch && retired)registry.write_epoch=epoch;
    }
    // Captures may perform legitimate retirement work. Do not call them under
    // the registry mutex, and do not let publication overtake that retirement.
}
}
SourceRuntimePolicyHold::SourceRuntimePolicyHold(const SourceRuntimeMemory &memory):memory_(&memory) {
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    auto &policy=registry.policies[&memory];
    if(policy.changes || policy.held)
        throw std::logic_error("Native publication requires quiescent source policies");
    policy.held=this;
}
SourceRuntimePolicyHold::SourceRuntimePolicyHold(SourceRuntimePolicyChange &change):memory_(change.memory_) {
    if(std::this_thread::get_id()!=change.executor_ || !change.active_)
        throw std::logic_error("Native publication requires its active creator policy admission");
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    const auto found=registry.policies.find(memory_);
    if(found==registry.policies.end() || found->second.changes!=1 || found->second.held)
        throw std::logic_error("Native publication requires its sole policy admission");
    found->second.changes=0;found->second.held=this;
    change.active_=false;
}
SourceRuntimePolicyHold::~SourceRuntimePolicyHold() {
    if(std::this_thread::get_id()!=executor_)std::terminate();
    if(!active_)return;
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    const auto found=registry.policies.find(memory_);
    if(found==registry.policies.end() || found->second.held!=this || found->second.changes)std::terminate();
    registry.policies.erase(found);
}
SourceRuntimePolicyChange::SourceRuntimePolicyChange(const SourceRuntimeMemory &memory):memory_(&memory) {
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    require_policy_change(registry,memory);
    auto &count=registry.policies[&memory].changes;
    if(count==std::numeric_limits<std::size_t>::max())
        throw std::overflow_error("Native source policy admission count exhausted");
    ++count;
}
SourceRuntimePolicyChange::SourceRuntimePolicyChange(SourceRuntimePolicyHold &hold):memory_(hold.memory_) {
    if(std::this_thread::get_id()!=hold.executor_ || !hold.active_)
        throw std::logic_error("Native publication requires its active creator policy hold");
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    const auto found=registry.policies.find(memory_);
    if(found==registry.policies.end() || found->second.held!=&hold || found->second.changes)
        throw std::logic_error("Native publication lost its exact retained policy hold");
    found->second.held=nullptr;found->second.changes=1;
    hold.active_=false;
}
SourceRuntimePolicyChange::~SourceRuntimePolicyChange() {
    if(std::this_thread::get_id()!=executor_)std::terminate();
    if(!active_)return;
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    const auto found=registry.policies.find(memory_);
    if(found==registry.policies.end() || !found->second.changes || found->second.held)std::terminate();
    if(!--found->second.changes)registry.policies.erase(found);
}
SourceRuntimeNativeWriteLease::SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,std::span<const void *const> allowed) noexcept
    :SourceRuntimeNativeWriteLease(memory,ranges,allowed,nullptr) {}
SourceRuntimeNativeWriteLease::SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,std::span<const void *const> allowed,
    const SourceRuntimeWriteSerial *serial_owner,Physical mode) noexcept
    :SourceRuntimeNativeWriteLease(memory,ranges,allowed,serial_owner,mode,nullptr) {}
SourceRuntimeNativeWriteLease::SourceRuntimeNativeWriteLease(const SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,std::span<const void *const> allowed,
    const SourceRuntimeWriteSerial *serial_owner,Physical mode,const SourceRuntimeNativeWriteLease *parent,
    const detail::SourceRuntimeExcludedWrites **deferred) noexcept {
    using Reason=SourceRuntimeNativeWriteRefusal;
    try {
        if(ranges.empty()){refusal_=Reason::Range;return;}
        auto &registry=native_write_guards();
        // A callback cannot recursively acquire registry permission. The
        // reference dispatcher intentionally retains all literal callbacks.
        if(registry.reference_dispatch){refusal_=Reason::ReferenceDispatch;return;}
        if(dispatch_slot(registry).depth){refusal_=Reason::Recursion;return;}
        std::unique_lock lock(registry.mutex);
        const auto p=registry.policies.find(&memory);
        if(parent) {
            if(mode!=Physical::Pin || !serial_owner || p==registry.policies.end() ||
               p->second.held!=parent || parent->executor_!=executor_ || parent->memory_!=&memory ||
               p->second.parent || std::any_of(p->second.physical.begin(),p->second.physical.end(),
                   [](const auto& pin){return pin.owns_lock();})) {
                refusal_=Reason::PolicyHold;return;
            }
        } else if(p!=registry.policies.end() && p->second.held) {
            refusal_=Reason::PolicyHold;return;
        }
        // Only the texture schedule can supply this mode. Its exact
        // synchronous clock binding retains one publication admission for
        // the entire operation. A second writer or policy change still wins.
        in_texture_clock_=mode==Physical::TextureClock;
        const auto changes=p==registry.policies.end()?0u:p->second.changes;
        if(changes!=std::size_t(in_texture_clock_)){refusal_=Reason::PolicyChange;return;}
        for(const auto &range:ranges)
            if(!range.bytes||range.bytes>0x100000000ull-range.address){refusal_=Reason::Range;return;}
        if(serial_owner) {
            const auto serial=registry.serials.find(&memory);
            if(serial_owner->memory_!=&memory || serial==registry.serials.end() ||
               serial->second.count!=serial_owner->counters_ || serial->second.every_store_subscribers) {
                refusal_=Reason::Observer;return;
            }
        }
        detail::SourceRuntimeDirtyPages *dirty{};
        if(const auto observers=registry.observers.find(&memory);observers!=registry.observers.end())
            for(const auto &[owner,callback]:observers->second) {
                // A hint owns no user callback. Record the tracker under
                // the lease so an actual raw admission can report its extent.
                if(const auto *pages=callback.target<std::reference_wrapper<detail::SourceRuntimeDirtyPages>>();
                   pages && owner==&pages->get() && !dirty) {
                    dirty=&pages->get();
                    continue;
                }
                // Retain this callback only under the exclusive BF640 lease.
                // The window must validate its executor, active fields and
                // exact destinations before accepting a single store.
                if(deferred && !*deferred) {
                    if(const auto *journal=local_journal(callback,dispatch_slot(registry))) {
                        *deferred=journal;
                        continue;
                    }
                }
                if(std::find(allowed.begin(),allowed.end(),owner)==allowed.end()){refusal_=Reason::Observer;return;}
            }
        NativeWriteGuards::PhysicalLocks pins;
        std::size_t pinned=0;
        if(const auto guards=registry.banks.find(&memory);guards!=registry.banks.end()) {
            const auto bounds=registry.guard_bounds.find(&memory);
            for(const auto &[owner,guard]:guards->second) {
                std::uint64_t inert{};
                if(bounds!=registry.guard_bounds.end())
                    if(const auto b=bounds->second.find(owner);b!=bounds->second.end())inert=b->second;
                for(const auto &range:ranges) {
                    const auto end=std::uint64_t(range.address)+range.bytes;
                    if(end<=inert)continue;
                    const auto* physical=guard.target<detail::PhysicalWriteGuard>();
                    if(mode==Physical::Reject || !physical || !physical->state || physical->all_ranges ||
                       inert!=0x80000000ull || range.address<inert) {
                        refusal_=Reason::Guard;return;
                    }
                    // The palette reader performs ordinary guarded accesses
                    // for every logical store. Preflight all extents, without
                    // borrowing a pointer or authorizing any later store.
                    if(mode==Physical::Checked) {
                        if(physical->state->protected_in(range.address,end)) {
                            refusal_=Reason::Guard;return;
                        }
                        continue;
                    }
                    // Each physical owner needs a single pin, even when a
                    // kernel publishes multiple fields in its allocation.
                    // Never wait or try to lock the same mutex twice.
                    auto& mutex=physical->state->mutex;
                    const auto owns=[&](const auto& pin){return pin.mutex()==&mutex;};
                    if(std::none_of(pins.begin(),pins.begin()+pinned,owns)) {
                        if(pinned==pins.size()){refusal_=Reason::Guard;return;}
                        auto& pin=pins[pinned++];
                        pin=std::unique_lock(mutex,std::try_to_lock);
                        if(!pin){refusal_=Reason::Guard;return;}
                    }
                    if(physical->state->protected_in(range.address,end)) {
                        refusal_=Reason::Guard;return;
                    }
                }
            }
        }
        auto& policy=registry.policies[&memory];
        if(pinned)policy.physical=std::move(pins);
        policy.parent=parent;
        policy.held=this;memory_=&memory;
        dirty_=dirty;
    }catch(...){memory_=nullptr;refusal_=Reason::Unavailable;} // Admission failure performs no source work.
}
void SourceRuntimeNativeWriteLease::admit_direct(std::uint32_t address,std::size_t bytes) const noexcept {
    if(dirty_)dirty_->mark(address,bytes);
}
SourceRuntimeNativeWriteLease::~SourceRuntimeNativeWriteLease() {
    if(!memory_)return;
    if(std::this_thread::get_id()!=executor_)std::terminate();
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    const auto p=registry.policies.find(memory_);
    if(p==registry.policies.end()||p->second.held!=this||
       p->second.changes!=std::size_t(in_texture_clock_))std::terminate();
    if(in_texture_clock_ || p->second.parent) {
        p->second.physical={};
        p->second.held=std::exchange(p->second.parent,nullptr);
    } else registry.policies.erase(p);
}
void source_runtime_register_write_guard(const SourceRuntimeMemory &memory,const void *owner,
    SourceRuntimeWriteGuard guard) {
    install_policy(&NativeWriteGuards::banks,memory,owner,guard,
        "Native write guard requires its actual resource owner","Native resource write guard already registered");
}
void source_runtime_register_write_guard(const SourceRuntimeMemory &memory,const void *owner,
    SourceRuntimeWriteGuard guard,std::uint64_t inert_through) {
    install_policy(&NativeWriteGuards::banks,memory,owner,guard,
        "Native write guard requires its actual resource owner","Native resource write guard already registered",
        inert_through);
}
void source_runtime_unregister_write_guard(const SourceRuntimeMemory &memory,const void *owner) {
    remove_policy(&NativeWriteGuards::banks,memory,owner);
}
void source_runtime_validate_write(const SourceRuntimeMemory &memory,std::uint32_t address,std::size_t bytes) {
    source_runtime_validate_write(memory,address,bytes,true);
}
void source_runtime_register_write_observer(const SourceRuntimeMemory &memory,const void *owner,SourceRuntimeWriteGuard observer){
    install_policy(&NativeWriteGuards::observers,memory,owner,observer,
        "Native write observer requires its owner","Native write observer already registered");
}
void source_runtime_unregister_write_observer(const SourceRuntimeMemory &memory,const void *owner){
    remove_policy(&NativeWriteGuards::observers,memory,owner);
}
namespace {
void count_write(SourceRuntimeWriteSerial::Counters &counters,bool owner,std::uint64_t words=1) noexcept {
    if(owner)counters.owner.store(counters.owner.load(std::memory_order_relaxed)+words,std::memory_order_relaxed);
    else counters.shared.fetch_add(words,std::memory_order_relaxed);
}
struct WriteDispatch;
thread_local const WriteDispatch *warm_write_dispatch{};
const bool pair_presentation_observers =
    std::getenv("HALO2_REFERENCE_PAIRED_POSE_WRITES")==nullptr;
const bool reuse_pose_range=std::getenv("HALO2_REFERENCE_POSE_RANGE_LOOKUP")==nullptr;
const bool inspect_physical_pages=[] {
    const auto* p=std::getenv("HALO2_REFERENCE_DISPATCH_PHYSICAL_WRITES");
    return !(p && *p);
}();
struct WriteDispatch {
    // The scalar path reads the bank, epoch and typed policy together.
    // Only an ordered callback dispatch needs the larger arrays below.
    const SourceRuntimeMemory *memory{};
    std::shared_ptr<const NativeWriteGuards::WriteEpoch> epoch;
    std::uint64_t guard_floor{};
    SourceRuntimeWriteSerial::Counters *serial{};
    detail::SourceRuntimeDirtyPages *dirty{};
    const detail::SourceRuntimeWordWatch *word_watch{};
    const detail::SourceRuntimeExcludedWrites *exclusion{};
    bool complete{},active{},owns_serial{};
    // Private to this thread. Never retain a pointer into a prior journal.
    mutable std::size_t pose_range{};
    // The live world and its optional bitmap owner can independently
    // protect the same page. Cache their identities, never permissions.
    std::size_t physical_count{},guard_count{},observer_count{};
    std::array<const detail::PhysicalProtection*,2> physical{};
    std::array<const SourceRuntimeWriteGuard *,16> guards{},observers{};
    std::array<std::uint64_t,16> bounds{};
    // Like the callbacks, these filters may be dereferenced only under the
    // registry borrow, after matching the current write-policy epoch.
    bool unobserved(std::uint32_t address,std::size_t bytes) const noexcept {
        return !observer_count || ((word_watch || exclusion) &&
            (!word_watch || word_watch->disjoint(address,bytes)) &&
            (!exclusion || exclusion->excludes(address,bytes)));
    }
    bool guards_clear(std::uint32_t address,std::uint64_t limit) const noexcept {
        if(limit<=guard_floor)return true;
        if(address<0x80000000u || limit<=address || limit>0x100000000ull ||
           !physical_count || physical_count!=guard_count)return false;
        // Same acquire loads, page order and guard order as PhysicalWriteGuard.
        // Rejections go to the regular callbacks for their original errors.
        for(std::size_t i=0;i<physical_count;++i)
            if(physical[i]->protected_in(address,limit))return false;
        return true;
    }
    ~WriteDispatch(){warm_write_dispatch=nullptr;}
};
thread_local WriteDispatch cached;
const bool fuse_direct_stores=[] {
    const auto *value=std::getenv("HALO2_REFERENCE_DIRECT_WRITE_FUSION");
    return !(value && *value);
}();
template<bool Store>
bool dispatch_write(NativeWriteGuards &registry,const SourceRuntimeMemory &memory,std::uint32_t address,
    std::size_t bytes,bool observe,const NativeWriteGuards::DispatchSlot &slot,
    std::byte *destination=nullptr,const std::byte *input=nullptr) {
    const auto limit=std::uint64_t(address)+bytes;
    // The borrowed callbacks stay alive until this dispatch completes. Recursive
    // writes use the original lookup so another bank cannot replace the outer
    // call's cached pointer arrays.
    if(!registry.reference_dispatch && !cached.active) {
        if(cached.memory!=&memory || cached.epoch!=registry.write_epoch) {
            cached.memory=&memory;cached.epoch=registry.write_epoch;
            cached.guard_count=cached.observer_count=cached.physical_count=0;cached.complete=true;cached.serial=nullptr;
            cached.word_watch=nullptr;cached.exclusion=nullptr;cached.dirty=nullptr;
            cached.guard_floor=std::numeric_limits<std::uint64_t>::max();
            const auto bounds=registry.guard_bounds.find(&memory);
            if(const auto bank=registry.banks.find(&memory);bank!=registry.banks.end()) {
                if(bank->second.size()>cached.guards.size())cached.complete=false;
                else for(const auto &[owner,callback]:bank->second) {
                    std::uint64_t bound=0;
                    if(bounds!=registry.guard_bounds.end())
                        if(const auto found=bounds->second.find(owner);found!=bounds->second.end())bound=found->second;
                    cached.guard_floor=std::min(cached.guard_floor,bound);
                    if(inspect_physical_pages && bound==0x80000000ull && cached.physical_count<cached.physical.size())
                        if(const auto* p=callback.target<detail::PhysicalWriteGuard>();p && !p->all_ranges && p->state)
                            cached.physical[cached.physical_count++]=p->state.get();
                    cached.bounds[cached.guard_count]=bound;cached.guards[cached.guard_count++]=&callback;
                }
            }
            if(const auto bank=registry.observers.find(&memory);bank!=registry.observers.end()) {
                if(bank->second.size()>cached.observers.size())cached.complete=false;
                else for(const auto &[owner,callback]:bank->second) {
                    const auto *pages=callback.target<std::reference_wrapper<detail::SourceRuntimeDirtyPages>>();
                    if(pages && owner==&pages->get() && !cached.dirty)cached.dirty=&pages->get();
                    else cached.observers[cached.observer_count++]=&callback;
                }
                if(cached.observer_count==1) {
                    if(const auto *watch=cached.observers[0]->target<std::reference_wrapper<detail::SourceRuntimeWordWatch>>())
                        cached.word_watch=&watch->get();
                    cached.exclusion=local_journal(*cached.observers[0],slot);
                } else if(cached.observer_count==2 && pair_presentation_observers) {
                    // Main-camera receipts and the presented-pose journal
                    // coexist during relocation. Recognize the exact pair in
                    // either owner order. Two watches, two journals, or any
                    // opaque observer still require the ordered callbacks.
                    for(unsigned i=0;i<2;++i) {
                        const auto *watch=cached.observers[i]->target<std::reference_wrapper<detail::SourceRuntimeWordWatch>>();
                        const auto *journal=local_journal(*cached.observers[1-i],slot);
                        if(watch && journal) {
                            cached.word_watch=&watch->get();
                            cached.exclusion=journal;
                            break;
                        }
                    }
                }
            }
            if(const auto serial=registry.serials.find(&memory);serial!=registry.serials.end()) {
                cached.serial=serial->second.count.get();
                cached.owns_serial=slot.owns(*cached.serial);
            }
            // Only the observer types are stable across stores. The watch
            // mask, rollback capacity and physical permissions are live.
            const bool typed=!cached.observer_count || cached.word_watch || cached.exclusion;
            warm_write_dispatch=cached.complete && typed ? &cached : nullptr;
        }
        if(cached.complete) {
            // Inert guards and absent observers cannot reenter dispatch. Keep
            // the per-store serial under the same borrow without a callback scope.
            if((!observe || cached.unobserved(address,bytes)) && cached.guards_clear(address,limit)) {
                if(observe && cached.dirty)cached.dirty->mark(address,bytes);
                if(observe && cached.serial)count_write(*cached.serial,cached.owns_serial);
                if constexpr(Store) {
                    // No policy callback could have changed the direct page.
                    if(fuse_direct_stores) {
                        transfer(destination,input,bytes);
                        return true;
                    }
                }
                return false;
            }
            struct Active {bool &flag;explicit Active(bool &p):flag(p){flag=true;}~Active(){flag=false;}} active(cached.active);
            for(std::size_t i=0;i<cached.guard_count;++i)if(limit>cached.bounds[i])(*cached.guards[i])(address,bytes);
            if(observe) {
                if(cached.dirty)cached.dirty->mark(address,bytes);
                if(cached.serial)count_write(*cached.serial,cached.owns_serial);
                for(std::size_t i=0;i<cached.observer_count;++i)(*cached.observers[i])(address,bytes);
            }
            return false;
        }
    }
    if(const auto bank=registry.banks.find(&memory);bank!=registry.banks.end()) {
        const auto bounds=registry.guard_bounds.find(&memory);
        for(const auto &[owner,guard]:bank->second) {
            if(bounds!=registry.guard_bounds.end())
                if(const auto found=bounds->second.find(owner);found!=bounds->second.end() && limit<=found->second)continue;
            guard(address,bytes);
        }
    }
    if(!observe)return false;
    if(const auto serial=registry.serials.find(&memory);serial!=registry.serials.end())
        count_write(*serial->second.count,slot.owns(*serial->second.count));
    if(const auto bank=registry.observers.find(&memory);bank!=registry.observers.end())
        for(const auto &[owner,observer]:bank->second){(void)owner;observer(address,bytes);}
    return false;
}
template<bool Store>
bool validate_or_store(const SourceRuntimeMemory &memory,std::uint32_t address,std::size_t bytes,
    bool observe,std::byte *destination=nullptr,const std::byte *input=nullptr) {
    if(!bytes)return false;
    auto &registry=native_write_guards();
    auto &slot=dispatch_slot(registry);
    if(!registry.reference_dispatch) {
        // Dekker handshake with WriteQuiescence: publish this slot, then check
        // for a writer; a writer publishes its flag, then drains every slot.
        bool borrowed=slot.depth!=0;
        if(!borrowed) {
            if(slot.executor) {
                slot.active.store(true,std::memory_order_relaxed);
                std::atomic_signal_fence(std::memory_order_seq_cst);
                borrowed=!registry.writer.load(std::memory_order_acquire);
            } else {
                slot.active.exchange(true,std::memory_order_seq_cst);
                borrowed=!registry.writer.load(std::memory_order_seq_cst);
            }
            if(!borrowed)slot.active.store(false,std::memory_order_release);
        }
        if(borrowed) {
            struct Borrow {
                NativeWriteGuards::DispatchSlot &slot;
                explicit Borrow(NativeWriteGuards::DispatchSlot &p):slot(p){++slot.depth;}
                ~Borrow(){if(!--slot.depth)slot.active.store(false,std::memory_order_release);}
            } borrow(slot);
            return dispatch_write<Store>(registry,memory,address,bytes,observe,slot,destination,input);
        }
    }
    std::shared_lock lock(registry.mutex);
    // A writer can send this call through the shared-lock path instead of
    // borrowing the slot. Its callbacks still must refuse recursive native
    // admission before trying to acquire this same mutex exclusively.
    struct DispatchDepth {
        NativeWriteGuards::DispatchSlot &slot;
        explicit DispatchDepth(NativeWriteGuards::DispatchSlot &p):slot(p){++slot.depth;}
        ~DispatchDepth(){--slot.depth;}
    } depth(slot);
    dispatch_write<false>(registry,memory,address,bytes,observe,slot);
    return false;
}
}
void source_runtime_validate_write(const SourceRuntimeMemory &memory,std::uint32_t address,std::size_t bytes,bool observe) {
    (void)validate_or_store<false>(memory,address,bytes,observe);
}
namespace {
const bool reference_warm_scalar_store=[] {
    const auto *value=std::getenv("HALO2_REFERENCE_WARM_SCALAR_STORE");
    return value && *value;
}();
// Keep the journal and physical checks out of the common four-byte case.
// The caller has already checked the current watch exactly once under the pin.
bool transfer_guarded(const WriteDispatch* cache,std::uint32_t address,
    std::span<const std::byte> input,std::byte *destination,bool checked_destination,bool silent) noexcept {
    const auto size=input.size();
    if(!cache->guards_clear(address,std::uint64_t(address)+size))return false;
    // Record only once the policy and physical extent are both admitted.
    // A cold render field must re-enter dispatch and reacquire its pointer.
    if(!silent && (!checked_destination || !cache->exclusion->try_capture(
        address,{destination,size},reuse_pose_range?&cache->pose_range:nullptr)))return false;
    if(cache->dirty)cache->dirty->mark(address,size);
    if(cache->serial)count_write(*cache->serial,cache->owns_serial);
    transfer(destination,input.data(),size);
    return true;
}
// The caller has pinned a complete typed policy and verified its epoch.
// No callbacks or allocations are allowed while using this dispatch slot.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
inline bool transfer_pinned(const WriteDispatch* cache,std::uint32_t address,
    std::span<const std::byte> input,std::byte *destination,bool checked_destination) noexcept {
    const auto size=input.size();
    if(cache->word_watch && !cache->word_watch->disjoint(address,size))return false;
    const bool silent=!cache->exclusion || cache->exclusion->excludes(address,size);
    if(size!=4 || !silent || std::uint64_t(address)+4>cache->guard_floor)
        return transfer_guarded(cache,address,input,destination,checked_destination,silent);
    if(cache->dirty)cache->dirty->mark(address,4);
    if(cache->serial)count_write(*cache->serial,cache->owns_serial);
    std::memmove(destination,input.data(),4);
    return true;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
inline bool try_warm_store(const SourceRuntimeMemory &memory,std::uint32_t address,
    std::span<const std::byte> input,std::byte *destination,bool allow_capture=true) noexcept {
    const auto size=input.size();
    // Both callers prove a single writable extent. Only ordinary write()
    // may record the previous value in a presentation rollback journal.
    if(!destination || !size || size>64u)return false;
    const auto *cache=warm_write_dispatch;
    auto *slot=write_executor_slot;
    if(!slot || slot->depth || !cache || cache->memory!=&memory || cache->active ||
       (std::uint64_t(address)+size>cache->guard_floor && !cache->physical_count))return false;
    auto &registry=native_write_guards();
    // Keep the cached serial and permissions alive through the transfer using
    // the same asymmetric borrow as the ordinary write. A writer or an old
    // epoch leaves this attempt untouched for the caller's scoped fallback.
    slot->active.store(true,std::memory_order_relaxed);
    std::atomic_signal_fence(std::memory_order_seq_cst);
    const bool current=!registry.writer.load(std::memory_order_acquire) && cache->epoch==registry.write_epoch;
    const bool admitted=current && transfer_pinned(cache,address,input,destination,allow_capture);
    slot->active.store(false,std::memory_order_release);
    return admitted;
}
}
bool SourceRuntimeNativeWriteLease::try_push_call_pair(SourceRuntimeMemory &memory,std::uint32_t top,
    std::uint32_t &cursor,CallWord argument,CallWord return_address,
    const SourceRuntimeWriteSerial &serial,const SourceRuntimeNativeWriteLease *parent) noexcept {
    return try_push_call_words(memory,top,cursor,std::array{argument,return_address},serial,parent);
}
bool SourceRuntimeNativeWriteLease::try_push_call_four(SourceRuntimeMemory &memory,std::uint32_t top,
    std::uint32_t &cursor,std::array<CallWord,4> words,
    const SourceRuntimeWriteSerial &serial,const SourceRuntimeNativeWriteLease *parent) noexcept {
    return try_push_call_words(memory,top,cursor,words,serial,parent);
}
template<std::size_t N>
bool SourceRuntimeNativeWriteLease::try_push_call_words(SourceRuntimeMemory &memory,std::uint32_t top,
    std::uint32_t &cursor,const std::array<CallWord,N> &words,
    const SourceRuntimeWriteSerial &serial,const SourceRuntimeNativeWriteLease *parent) noexcept {
    static_assert(N==2 || N==4);
    constexpr std::uint32_t bytes=N*4u,retained=N==4?12u:0u,extent=bytes+retained;
    const auto *cache=warm_write_dispatch;
    const auto *slot=write_executor_slot;
    if(std::endian::native!=std::endian::little || top<bytes || (top&3u) || top>0x80000000u-retained ||
       !slot || slot->depth || !cache || cache->active || cache->memory!=&memory ||
       !fuse_direct_stores || reference_warm_scalar_store || serial.memory_!=&memory)return false;
    try {
        // The epoch protects cached dispatch identity, but a lease can
        // change without retiring it. Pin both through the last store.
        auto &registry=native_write_guards();
        std::shared_lock lock(registry.mutex,std::try_to_lock);
        if(!lock || registry.reference_dispatch || cache->epoch!=registry.write_epoch ||
           !cache->owns_serial || cache->serial!=serial.counters_.get() ||
           top+retained>cache->guard_floor || !cache->unobserved(top-bytes,extent))return false;
        const auto policy=registry.policies.find(&memory);
        if(parent) {
            if(policy==registry.policies.end() || policy->second.held!=parent ||
               policy->second.changes || policy->second.parent || parent->memory_!=&memory ||
               parent->executor_!=std::this_thread::get_id() ||
               std::any_of(policy->second.physical.begin(),policy->second.physical.end(),
                   [](const auto &pin){return pin.owns_lock();}))return false;
        } else if(policy!=registry.policies.end())return false;
        const auto subscribers=registry.serials.find(&memory);
        if(subscribers==registry.serials.end() || subscribers->second.every_store_subscribers)return false;
        const auto stack=memory.try_write_extent(top-bytes,extent);
        if(!stack)return false;
        const auto pc=std::as_bytes(std::span(&cursor,1));
        const std::less<const std::byte*> before;
        if(before(pc.data(),stack->data()+extent) && before(stack->data(),pc.data()+4u))return false;
        for(std::uint32_t i=0;i<N;++i) {
            const auto offset=bytes-4u*(i+1u);
            const auto word=words[i];
            cursor=word.instruction;
            if(cache->dirty)cache->dirty->mark(top-bytes+offset,4u);
            count_write(*cache->serial,true);
            std::memcpy(const_cast<std::byte *>(stack->data())+offset,&word.value,4u);
        }
        return true;
    } catch(...) {return false;} // The checked writes above are noexcept.
}
bool SourceRuntimeMemory::try_callback_free_write(std::uint32_t address,std::span<const std::byte> input) noexcept {
    const auto size=input.size();
    if(size!=4u && size!=2u && size!=1u)return false;
    if(const auto *page=direct_page(address,size))
        return page->writable && try_warm_store(*this,address,input,page->bytes+(address&4095u),false);
    // Camera globals and command queue headers often occupy part of a
    // page. A partial entry has the same authority as the ordinary write
    // path only within a single committed, privately unguarded allocation.
    if(!direct_partial_scalar_writes)return false;
    const auto *edge=small_entry(address);
    if(!edge || !edge->writable || !edge->covers(address,size))return false;
    return try_warm_store(*this,address,input,edge->writable+(address-edge->base),false);
}
void detail::SourceRuntimeExcludedWrites::publish(SourceRuntimeMemory &memory,std::span<const Field> fields) {
    static const bool reference=std::getenv("HALO2_REFERENCE_POSE_FIELDS")!=nullptr;
    const auto *cache=warm_write_dispatch;
    auto *slot=write_executor_slot;
    if(!reference && fields.size()<=4 && fuse_direct_stores && !reference_warm_scalar_store &&
       slot && !slot->depth && cache && cache->memory==&memory && cache->complete &&
       !cache->active && cache->exclusion) {
        auto &registry=native_write_guards();
        slot->active.store(true,std::memory_order_relaxed);
        std::atomic_signal_fence(std::memory_order_seq_cst);
        if(!registry.writer.load(std::memory_order_acquire) && cache->epoch==registry.write_epoch) {
            while(!fields.empty()) {
                const auto &[address,value]=fields.front();
                if(value.empty() || value.size()>64)break;
                const auto *page=memory.direct_page(address,value.size());
                if(!page || !page->writable ||
                   !transfer_pinned(cache,address,value,page->bytes+(address&4095u),true))break;
                fields=fields.subspan(1);
            }
        }
        slot->active.store(false,std::memory_order_release);
    }
    // An observer may change any later field's owner or reject that store.
    // Restart ordinary dispatch at the first unconsumed field only.
    for(const auto &[address,value]:fields)memory.write(address,value);
}
void detail::SourceRuntimeExcludedWrites::restore(SourceRuntimeMemory &memory,
    std::span<const Store> stores,std::span<const std::byte> arena) {
    static const bool reference=std::getenv("HALO2_REFERENCE_POSE_RESTORE")!=nullptr;
    while(!stores.empty()) {
        const auto *cache=warm_write_dispatch;
        auto *slot=write_executor_slot;
        if(!reference && fuse_direct_stores && !reference_warm_scalar_store &&
           slot && !slot->depth && cache && cache->memory==&memory &&
           cache->complete && !cache->active && (!cache->observer_count ||
               (pair_presentation_observers && cache->observer_count==1 && cache->word_watch))) {
            auto &registry=native_write_guards();
            // Pin the policy just as for a warm scalar store. Keep a bound
            // on writer latency even when the journal has thousands of rows.
            slot->active.store(true,std::memory_order_relaxed);
            std::atomic_signal_fence(std::memory_order_seq_cst);
            const auto initial=stores.size();
            if(!registry.writer.load(std::memory_order_acquire) && cache->epoch==registry.write_epoch) {
                while(!stores.empty() && initial-stores.size()<32) {
                    const auto &row=stores.back();
                    const auto *page=memory.direct_page(row.address,row.size);
                    if(!page || !page->writable ||
                       !cache->unobserved(row.address,row.size) ||
                       !cache->guards_clear(row.address,std::uint64_t(row.address)+row.size) ||
                       row.offset>arena.size() || row.size>arena.size()-row.offset)break;
                    if(cache->dirty)cache->dirty->mark(row.address,row.size);
                    if(cache->serial)count_write(*cache->serial,cache->owns_serial);
                    transfer(page->bytes+(row.address&4095u),arena.data()+row.offset,row.size);
                    stores=stores.first(stores.size()-1);
                }
            }
            slot->active.store(false,std::memory_order_release);
            if(initial-stores.size()==32 || stores.empty())continue;
        }
        // A policy callback, a partial page or a cold executor resumes
        // exactly at the first remaining preimage. Never replay the prefix.
        const auto row=stores.back();
        if(row.offset>arena.size() || row.size>arena.size()-row.offset)
            throw std::out_of_range("Presented WORLD preimage outside the restore arena");
        memory.write(row.address,arena.subspan(row.offset,row.size));
        stores=stores.first(stores.size()-1);
    }
}
SourceRuntimeWriteSerial::SourceRuntimeWriteSerial(const SourceRuntimeMemory &memory)
    :SourceRuntimeWriteSerial(memory,Visibility::EveryStore) {}
SourceRuntimeWriteSerial::SourceRuntimeWriteSerial(const SourceRuntimeMemory &memory,Visibility visibility)
    :memory_(&memory),visibility_(visibility) {
    SourceRuntimePolicyChange admission(memory);
    const auto epoch=std::make_shared<NativeWriteGuards::WriteEpoch>();
    auto &registry=native_write_guards();
    auto created=std::make_shared<Counters>(dispatch_slot(registry).executor);
    std::unique_lock lock(registry.mutex);
    WriteQuiescence quiescent(registry);
    auto &serial=registry.serials[&memory];
    if(!serial.count)serial.count=std::move(created);
    ++serial.subscribers;
    if(visibility_!=Visibility::CallBoundary)++serial.every_store_subscribers;
    counters_=serial.count;
    base_=serial.count->owner.load(std::memory_order_relaxed)+serial.count->shared.load(std::memory_order_relaxed);
    registry.write_epoch=epoch;
}
SourceRuntimeWriteSerial::~SourceRuntimeWriteSerial() {
    SourceRuntimePolicyChange admission(*memory_);
    const auto epoch=std::make_shared<NativeWriteGuards::WriteEpoch>();
    auto &registry=native_write_guards();
    std::unique_lock lock(registry.mutex);
    WriteQuiescence quiescent(registry);
    const auto serial=registry.serials.find(memory_);
    if(serial!=registry.serials.end()) {
        if(visibility_!=Visibility::CallBoundary)--serial->second.every_store_subscribers;
        if(!--serial->second.subscribers)registry.serials.erase(serial);
    }
    registry.write_epoch=epoch;
}
std::uint64_t SourceRuntimeWriteSerial::load() const noexcept {
    return counters_->owner.load(std::memory_order_relaxed)+counters_->shared.load(std::memory_order_relaxed)-base_;
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert) noexcept
    :lease_(memory,ranges,inert,&serial),serial_(serial) {
    admit(memory,ranges);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    const std::array<SourceRuntimeNativeWriteRange,4> &ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,ShadowSetup) noexcept
    :lease_(memory,ranges,inert,&serial),serial_(serial) {
    admit(memory,ranges,4);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    const std::array<SourceRuntimeNativeWriteRange,4> &ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,StationarySnapshot) noexcept
    :lease_(memory,ranges,inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    admit(memory,ranges,4);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    SourceRuntimeNativeWriteRange range,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,SwarmStack) noexcept
    :lease_(memory,std::span(&range,1),inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    bind_outputs(memory,std::span(&range,1),1);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    const std::array<SourceRuntimeNativeWriteRange,5> &ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,ChannelPosition) noexcept
    :lease_(memory,ranges,inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    bind_outputs(memory,ranges,5);
}
bool SourceRuntimeNativeWriteWindow::bind_outputs(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,std::size_t limit) noexcept {
    if(!lease_ || ranges.size()>limit || ranges.size()>blocks_.size())return false;
    decltype(blocks_) checked{};
    for(std::size_t i=0;i<ranges.size();++i) {
        const auto [address,size]=ranges[i];
        const auto extent=memory.try_write_extent(address,size);
        if(!extent)return false;
        checked[i]={address,std::uint32_t(size-1),const_cast<std::byte*>(extent->data())};
    }
    blocks_=checked;
    return true;
}
void SourceRuntimeNativeWriteWindow::admit(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,std::size_t limit) noexcept {
    if(!bind_outputs(memory,ranges,limit))return;
    // The window escapes ordinary dispatch. Mark every admitted block
    // once, only after the entire physical and virtual preflight succeeded.
    for(const auto& range:ranges)lease_.admit_direct(range.address,range.bytes);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    SourceRuntimeNativeWriteRange range,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,BitmapStamp) noexcept
    :lease_(memory,std::span(&range,1),inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    if(range.bytes==4u)bind_outputs(memory,std::span(&range,1),1);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,ModelSections) noexcept
    :lease_(memory,ranges,inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    // The only writes under this pin are marked_store() calls. Each reports
    // its own exact dirty extent, including duplicate ages and cached holes.
    if(ranges.size()==3)bind_outputs(memory,ranges,3);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,PinPhysicalPages) noexcept
    :lease_(memory,ranges,inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    admit(memory,ranges);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,TextureClock clock) noexcept
    :lease_(memory,ranges,inert,&serial,clock.bound ? SourceRuntimeNativeWriteLease::Physical::TextureClock :
                                                    SourceRuntimeNativeWriteLease::Physical::Pin),serial_(serial) {
    admit(memory,ranges,blocks_.size());
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    SourceRuntimeNativeWriteRange range,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,PinPhysicalPages) noexcept
    :SourceRuntimeNativeWriteWindow(memory,std::span(&range,1),serial,inert,PinPhysicalPages{}) {}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    SourceRuntimeNativeWriteRange range,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,WithinCall call) noexcept
    :lease_(memory,std::span(&range,1),inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin,
            &call.parent),serial_(serial) {
    admit(memory,std::span(&range,1));
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    const std::array<SourceRuntimeNativeWriteRange,2> &ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,WithinCall call,const void *key) noexcept
    :lease_(memory,ranges,inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin,
            &call.parent),serial_(serial) {
    // 2835B0's last state field is one byte. Do not include padding.
    if(ranges[0].bytes==0x60u && ranges[1].bytes==0x45u)admit_placement(memory,ranges,key);
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    const std::array<SourceRuntimeNativeWriteRange,3> &ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,WithinCall call,const void *key) noexcept
    :lease_(memory,ranges,inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin,
            &call.parent),serial_(serial) {
    for(const auto& range:ranges)if(range.bytes!=16u)return;
    admit_placement(memory,ranges,key);
}
template<std::size_t N>
void SourceRuntimeNativeWriteWindow::admit_placement(SourceRuntimeMemory &memory,
    const std::array<SourceRuntimeNativeWriteRange,N> &ranges,const void *key) noexcept {
    static_assert(N==2 || N==3);
    if(!lease_ || !key)return;
    using Fields=detail::SourceRuntimeRenderFields;
    // Each field can sit on a separate page. All fields must already
    // be private on this exact executor before preparing the first one.
    // Even a refused attempt must not claim any new journal bytes.
    try {
        auto &registry=native_write_guards();
        std::shared_lock lock(registry.mutex);
        const auto observers=registry.observers.find(&memory);
        if(observers==registry.observers.end())return;
        const auto hit=observers->second.find(key);
        if(hit==observers->second.end())return;
        const auto *journal=local_journal(hit->second,dispatch_slot(registry));
        if(!journal)return;
        for(std::size_t i=0;i<ranges.size();++i) {
            const auto [at,n]=ranges[i];
            if((at&4095u)>4096u-n || !journal->owns_fields(memory,at,n))return;
            for(std::size_t j=0;j<i;++j)
                if(at<std::uint64_t(ranges[j].address)+ranges[j].bytes &&
                   ranges[j].address<std::uint64_t(at)+n)return;
        }
    } catch(...) {return;}
    for(const auto& range:ranges)
        if(!Fields::prepare_owned(memory,range.address,range.bytes))return;
    decltype(blocks_) checked{};
    const std::less<const std::byte*> before;
    for(std::size_t i=0;i<ranges.size();++i) {
        const auto [at,n]=ranges[i];
        const auto extent=memory.try_write_extent(at,n);
        if(!extent)return;
        for(std::size_t j=0;j<i;++j)
            if(before(extent->data(),checked[j].bytes+ranges[j].bytes) &&
               before(checked[j].bytes,extent->data()+n))return;
        checked[i]={at,std::uint32_t(n-1u),const_cast<std::byte*>(extent->data())};
    }
    for(const auto& range:ranges)lease_.admit_direct(range.address,range.bytes);
    blocks_=checked;
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    SourceRuntimeNativeWriteRange range,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,WithinRenderFields call) noexcept
    :lease_(memory,std::span(&range,1),inert,&serial,SourceRuntimeNativeWriteLease::Physical::Pin,
            &call.parent),serial_(serial) {
    if(!lease_ || !call.journal)return;
    const auto extent=memory.try_write_extent(range.address,range.bytes);
    if(!extent)return;
    // Resolve the journal under the lease, even if a previous display
    // registered one under the same key. A wrapped callback, rollback
    // journal or different executor must see ordinary ordered writes.
    try {
        auto &registry=native_write_guards();
        std::shared_lock lock(registry.mutex);
        const auto observers=registry.observers.find(&memory);
        if(observers==registry.observers.end())return;
        const auto hit=observers->second.find(call.journal);
        if(hit==observers->second.end())return;
        const auto *journal=local_journal(hit->second,dispatch_slot(registry));
        if(!journal || !journal->capture_fields(memory,range.address,*extent))return;
    } catch(...) {return;}
    lease_.admit_direct(range.address,range.bytes);
    blocks_[0]={range.address,std::uint32_t(range.bytes-1u),const_cast<std::byte*>(extent->data())};
}
SourceRuntimeNativeWriteWindow::SourceRuntimeNativeWriteWindow(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> rows,const SourceRuntimeWriteSerial &serial,
    const void *receipt,DeferredNodes frame) noexcept
    :lease_(memory,rows,std::span(&receipt,1),&serial,SourceRuntimeNativeWriteLease::Physical::Pin,
            nullptr,&frame.journal),serial_(serial) {
    if(!lease_ || !receipt || rows.empty() || rows.size()>2)return;
    if(!frame.journal) {
        admit(memory,rows);
        return;
    }
    if(!bind_outputs(memory,rows,2))return;
    const auto first=rows.front().address;
    const auto length=rows.back().address-first+rows.back().bytes;
    const auto extent=memory.try_write_extent(first,length);
    if(!extent || !frame.journal->capture_nodes(memory,rows,*extent)) {
        blocks_={};
        return;
    }
    for(const auto &row:rows)lease_.admit_direct(row.address,row.bytes);
    frame.claimed=true;
}
SourceRuntimeNativeWriteWindow::~SourceRuntimeNativeWriteWindow() {
    if(writes_)count_write(*serial_.counters_,dispatch_slot(native_write_guards()).owns(*serial_.counters_),writes_);
}
bool SourceRuntimeNativeWriteWindow::store_scan_words(SourceRuntimeMemory &memory,
    std::span<const SourceRuntimeNativeWriteRange> ranges,const SourceRuntimeWriteSerial &serial,
    std::span<const void *const> inert,std::span<const IndexedWord> stores) noexcept {
    std::array<std::byte*,17> destinations;
    if(ranges.empty() || ranges.size()>destinations.size() || stores.empty() ||
       stores.size()>5+3*16 || std::endian::native!=std::endian::little)return false;
    const SourceRuntimeNativeWriteLease lease(memory,ranges,inert,&serial,
                                              SourceRuntimeNativeWriteLease::Physical::Pin);
    if(!lease)return false;
    for(std::size_t i=0;i<ranges.size();++i) {
        const auto [address,size]=ranges[i];
        const auto extent=memory.try_write_extent(address,size);
        if(!extent || extent->size()!=size)return false;
        destinations[i]=const_cast<std::byte*>(extent->data());
    }
    for(const auto &store:stores)
        if(store.range>=ranges.size() || store.offset+sizeof(store.value)>ranges[store.range].bytes)
            return false;
    // Even the last resource can be protected or uncommitted. Do not dirty
    // an earlier page, consume a serial or save a register until all pass.
    for(const auto &range:ranges)lease.admit_direct(range.address,range.bytes);
    for(const auto &store:stores)
        std::memcpy(destinations[store.range]+store.offset,&store.value,sizeof(store.value));
    count_write(*serial.counters_,dispatch_slot(native_write_guards()).owns(*serial.counters_),stores.size());
    return true;
}
bool source_runtime_try_write_words(SourceRuntimeMemory &memory,std::uint32_t address,std::span<const std::uint32_t> words,
    const SourceRuntimeWriteSerial &serial,std::span<const void *const> inert_observers) noexcept {
    if(std::endian::native!=std::endian::little || words.empty() ||
       words.size()>(0x100000000ull-address)/sizeof(std::uint32_t))return false;
    const auto input=std::as_bytes(words);
    const SourceRuntimeNativeWriteRange range{address,input.size()};
    const SourceRuntimeNativeWriteLease lease(memory,std::span(&range,1),inert_observers,&serial);
    if(!lease)return false;
    const auto target=memory.try_write_extent(address,input.size());
    if(!target)return false;
    // Overlapping input could be changed by earlier scalar writes. Keep that
    // sequence on the caller's ordinary fallback.
    const std::less<const std::byte*> before;
    if(before(target->data(),input.data()+input.size()) &&
       before(input.data(),target->data()+target->size()))return false;
    lease.admit_direct(address,input.size());
    count_write(*serial.counters_,dispatch_slot(native_write_guards()).owns(*serial.counters_),words.size());
    std::memcpy(const_cast<std::byte*>(target->data()),input.data(),input.size());
    return true;
}
void source_runtime_register_topology_guard(const SourceRuntimeMemory &memory,const void *owner,SourceRuntimeWriteGuard guard){
    install_policy(&NativeWriteGuards::topology,memory,owner,guard,
        "Native topology guard requires its owner","Native topology guard already registered");
}
void source_runtime_unregister_topology_guard(const SourceRuntimeMemory &memory,const void *owner){
    remove_policy(&NativeWriteGuards::topology,memory,owner);
}
void source_runtime_validate_topology(const SourceRuntimeMemory &memory,std::uint32_t address,std::size_t bytes){
    auto &registry=native_write_guards();std::shared_lock lock(registry.mutex);
    const auto bank=registry.topology.find(&memory);if(bank==registry.topology.end())return;
    for(const auto &[owner,guard]:bank->second){(void)owner;guard(address,bytes);}
}
void source_runtime_register_topology_observer(const SourceRuntimeMemory &memory,const void *owner,SourceRuntimeWriteGuard observer){
    install_policy(&NativeWriteGuards::topology_observers,memory,owner,observer,
        "Native topology observer requires its owner","Native topology observer already registered");
}
void source_runtime_unregister_topology_observer(const SourceRuntimeMemory &memory,const void *owner){
    remove_policy(&NativeWriteGuards::topology_observers,memory,owner);
}
void source_runtime_observe_topology(const SourceRuntimeMemory &memory,std::uint32_t address,std::size_t bytes) noexcept {
    auto &registry=native_write_guards();std::shared_lock lock(registry.mutex);
    const auto bank=registry.topology_observers.find(&memory);if(bank==registry.topology_observers.end())return;
    for(const auto &[owner,observer]:bank->second){(void)owner;observer(address,bytes);}
}
} // namespace halo2
