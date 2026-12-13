// Shared by the ordinary memory owner and its ABI-compatible delivery freeze.
#include <mutex>
#include <shared_mutex>
#include <limits>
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
    // Dispatch owner stores alone (single writer); other threads use RMW.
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
    struct PolicyState {const void *held{};std::size_t changes{};};
    std::map<const SourceRuntimeMemory *,PolicyState> policies;
    // A retained identity avoids wraparound and address-reuse ambiguity in
    // per-thread dispatch caches. Only successful write-policy changes retire
    // it; publication admission and topology-only policies do not change it.
    std::shared_ptr<const WriteEpoch> write_epoch=std::make_shared<WriteEpoch>();
    const bool reference_dispatch=[] {const auto *p=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");return p && *p;}();
    // Write dispatch borrows policy callbacks through a per-thread slot rather
    // than the shared mutex. Write-policy changes quiesce every active slot
    // while holding the unique mutex, as draining shared readers did before.
    struct alignas(64) DispatchSlot {std::atomic<bool> active{false};unsigned depth{};bool owner{};};
    std::mutex slot_mutex;
    std::vector<const DispatchSlot *> slots;
    // One dispatching thread may publish its slot with only a compiler fence;
    // a policy writer on any other thread issues the process-wide barrier.
    const bool asymmetric_barrier=[] {
#if defined(__linux__) && defined(__NR_membarrier)
        return syscall(__NR_membarrier,MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED,0,0)==0;
#else
        return false;
#endif
    }();
    const DispatchSlot *owner{}; // Guarded by slot_mutex.
    std::atomic<bool> owner_vacant{asymmetric_barrier};
    std::atomic<bool> writer{false};
};
NativeWriteGuards &native_write_guards(){static NativeWriteGuards guards;return guards;}
thread_local NativeWriteGuards::DispatchSlot *write_executor_slot{};
struct DispatchSlotOwner {
    NativeWriteGuards &registry;
    NativeWriteGuards::DispatchSlot slot;
    explicit DispatchSlotOwner(NativeWriteGuards &owner):registry(owner) {
        std::lock_guard lock(registry.slot_mutex);registry.slots.push_back(&slot);
    }
    ~DispatchSlotOwner() {
        std::lock_guard lock(registry.slot_mutex);std::erase(registry.slots,&slot);
        if(registry.owner==&slot){
            write_executor_slot=nullptr;
            registry.owner=nullptr;registry.owner_vacant.store(true,std::memory_order_relaxed);
        }
    }
};
NativeWriteGuards::DispatchSlot &dispatch_slot(NativeWriteGuards &registry) {
    thread_local DispatchSlotOwner owner(registry);return owner.slot;
}
void claim_dispatch_owner(NativeWriteGuards &registry,NativeWriteGuards::DispatchSlot &slot) {
    std::lock_guard lock(registry.slot_mutex);
    if(registry.owner || !registry.asymmetric_barrier)return;
    registry.owner=&slot;slot.owner=true;write_executor_slot=&slot;
    registry.owner_vacant.store(false,std::memory_order_relaxed);
}
// Held with the unique registry mutex for every dispatch-visible change.
// New dispatchers see the writer flag and wait on the shared mutex instead.
struct WriteQuiescence {
    NativeWriteGuards &registry;
    explicit WriteQuiescence(NativeWriteGuards &owner):registry(owner) {
        // A shared-locked callback could never acquire the unique mutex; keep
        // that exclusion explicit instead of waiting on this thread's slot.
        const auto &mine=dispatch_slot(registry);
        if(mine.depth)
            throw std::logic_error("Native write policy cannot change during its own write dispatch");
        std::lock_guard lock(registry.slot_mutex);
        registry.writer.store(true,std::memory_order_seq_cst);
#if defined(__linux__) && defined(__NR_membarrier)
        // The owner's slot store and writer load are separated only by a
        // compiler fence; this barrier orders them against the flag above.
        if(registry.owner && registry.owner!=&mine &&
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
bool write_policy(PolicyMap NativeWriteGuards::*member) {
    return member==&NativeWriteGuards::banks || member==&NativeWriteGuards::observers;
}
void install_policy(PolicyMap NativeWriteGuards::*member,const SourceRuntimeMemory &memory,const void *owner,
    SourceRuntimeWriteGuard &argument,const char *missing,const char *duplicate,std::uint64_t bound=0) {
    SourceRuntimePolicyChange admission(memory);
    SourceRuntimeWriteGuard incoming;incoming.swap(argument);
    if(!owner || !incoming)throw std::invalid_argument(missing);
    const auto epoch=write_policy(member)?std::make_shared<NativeWriteGuards::WriteEpoch>():nullptr;
    auto &registry=native_write_guards();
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
    SourceRuntimePolicyChange admission(memory);
    const auto epoch=write_policy(member)?std::make_shared<NativeWriteGuards::WriteEpoch>():nullptr;
    auto &registry=native_write_guards();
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
    const SourceRuntimeWriteSerial *serial_owner) noexcept {
    using Reason=SourceRuntimeNativeWriteRefusal;
    try {
        if(ranges.empty()){refusal_=Reason::Range;return;}
        auto &registry=native_write_guards();
        // A callback cannot recursively acquire registry permission. The
        // reference dispatcher intentionally retains all literal callbacks.
        if(registry.reference_dispatch){refusal_=Reason::ReferenceDispatch;return;}
        if(dispatch_slot(registry).depth){refusal_=Reason::Recursion;return;}
        std::unique_lock lock(registry.mutex);
        if(const auto p=registry.policies.find(&memory);p!=registry.policies.end()) {
            if(p->second.held){refusal_=Reason::PolicyHold;return;}
            if(p->second.changes){refusal_=Reason::PolicyChange;return;}
        }
        for(const auto &range:ranges)
            if(!range.bytes||range.bytes>0x100000000ull-range.address){refusal_=Reason::Range;return;}
        if(serial_owner) {
            const auto serial=registry.serials.find(&memory);
            if(serial_owner->memory_!=&memory || serial==registry.serials.end() ||
               serial->second.count!=serial_owner->counters_ || serial->second.every_store_subscribers) {
                refusal_=Reason::Observer;return;
            }
        }
        if(const auto observers=registry.observers.find(&memory);observers!=registry.observers.end())
            for(const auto &[owner,callback]:observers->second) {
                (void)callback;
                if(std::find(allowed.begin(),allowed.end(),owner)==allowed.end()){refusal_=Reason::Observer;return;}
            }
        if(const auto guards=registry.banks.find(&memory);guards!=registry.banks.end()) {
            const auto bounds=registry.guard_bounds.find(&memory);
            for(const auto &[owner,guard]:guards->second) {
                (void)guard;std::uint64_t inert{};
                if(bounds!=registry.guard_bounds.end())
                    if(const auto b=bounds->second.find(owner);b!=bounds->second.end())inert=b->second;
                for(const auto &range:ranges)if(std::uint64_t(range.address)+range.bytes>inert){refusal_=Reason::Guard;return;}
            }
        }
        registry.policies[&memory].held=this;memory_=&memory;
    }catch(...){memory_=nullptr;refusal_=Reason::Unavailable;} // Admission failure performs no source work.
}
SourceRuntimeNativeWriteLease::~SourceRuntimeNativeWriteLease() {
    if(!memory_)return;
    if(std::this_thread::get_id()!=executor_)std::terminate();
    auto &registry=native_write_guards();std::unique_lock lock(registry.mutex);
    const auto p=registry.policies.find(memory_);
    if(p==registry.policies.end()||p->second.held!=this||p->second.changes)std::terminate();
    registry.policies.erase(p);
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
struct WriteDispatch {
    const SourceRuntimeMemory *memory{};
    std::shared_ptr<const NativeWriteGuards::WriteEpoch> epoch;
    std::array<const SourceRuntimeWriteGuard *,16> guards{},observers{};
    std::array<std::uint64_t,16> bounds{};
    std::uint64_t guard_floor{};
    SourceRuntimeWriteSerial::Counters *serial{};
    std::size_t guard_count{},observer_count{};
    bool complete{},active{};
    ~WriteDispatch(){warm_write_dispatch=nullptr;}
};
thread_local WriteDispatch cached;
const bool fuse_direct_stores=[] {
    const auto *value=std::getenv("HALO2_REFERENCE_DIRECT_WRITE_FUSION");
    return !(value && *value);
}();
template<bool Store>
bool dispatch_write(NativeWriteGuards &registry,const SourceRuntimeMemory &memory,std::uint32_t address,
    std::size_t bytes,bool observe,bool owner,std::byte *destination=nullptr,const std::byte *input=nullptr) {
    const auto limit=std::uint64_t(address)+bytes;
    // The borrowed callbacks stay alive until this dispatch completes. Recursive
    // writes use the original lookup so another bank cannot replace the outer
    // call's cached pointer arrays.
    if(!registry.reference_dispatch && !cached.active) {
        if(cached.memory!=&memory || cached.epoch!=registry.write_epoch) {
            cached.memory=&memory;cached.epoch=registry.write_epoch;
            cached.guard_count=cached.observer_count=0;cached.complete=true;cached.serial=nullptr;
            cached.guard_floor=std::numeric_limits<std::uint64_t>::max();
            const auto bounds=registry.guard_bounds.find(&memory);
            if(const auto bank=registry.banks.find(&memory);bank!=registry.banks.end()) {
                if(bank->second.size()>cached.guards.size())cached.complete=false;
                else for(const auto &[owner,callback]:bank->second) {
                    std::uint64_t bound=0;
                    if(bounds!=registry.guard_bounds.end())
                        if(const auto found=bounds->second.find(owner);found!=bounds->second.end())bound=found->second;
                    cached.guard_floor=std::min(cached.guard_floor,bound);
                    cached.bounds[cached.guard_count]=bound;cached.guards[cached.guard_count++]=&callback;
                }
            }
            if(const auto bank=registry.observers.find(&memory);bank!=registry.observers.end()) {
                if(bank->second.size()>cached.observers.size())cached.complete=false;
                else for(const auto &[owner,callback]:bank->second){(void)owner;cached.observers[cached.observer_count++]=&callback;}
            }
            if(const auto serial=registry.serials.find(&memory);serial!=registry.serials.end())
                cached.serial=serial->second.count.get();
            warm_write_dispatch=&cached;
        }
        if(cached.complete) {
            // Inert guards and absent observers cannot reenter dispatch. Keep
            // the per-store serial under the same borrow without a callback scope.
            if(limit<=cached.guard_floor && (!observe || !cached.observer_count)) {
                if(observe && cached.serial)count_write(*cached.serial,owner);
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
                if(cached.serial)count_write(*cached.serial,owner);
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
        count_write(*serial->second.count,owner);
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
        if(!slot.depth && !slot.owner && registry.owner_vacant.load(std::memory_order_relaxed))
            claim_dispatch_owner(registry,slot);
        // Dekker handshake with WriteQuiescence: publish this slot, then check
        // for a writer; a writer publishes its flag, then drains every slot.
        bool borrowed=slot.depth!=0;
        if(!borrowed) {
            if(slot.owner) {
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
            return dispatch_write<Store>(registry,memory,address,bytes,observe,slot.owner,destination,input);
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
    dispatch_write<false>(registry,memory,address,bytes,observe,slot.owner);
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
bool try_warm_scalar_store(const SourceRuntimeMemory &memory,std::uint32_t address,
    std::span<const std::byte> input,std::byte *destination=nullptr) noexcept {
    const auto size=input.size();
    if(size!=1u && size!=2u && size!=4u)return false;
    // A cold executor must reach ordinary write() before it has a usable
    // slot and policy cache. Neither acquisition belongs in this route.
    const auto *cache=warm_write_dispatch;
    auto *slot=write_executor_slot;
    if(!slot || slot->depth || !cache || cache->memory!=&memory || !cache->complete || cache->active ||
       cache->observer_count || std::uint64_t(address)+size>cache->guard_floor)return false;
    if(!destination) {
        const auto *page=memory.direct_page(address,size);
        if(!page || !page->writable)return false;
        destination=page->bytes+(address&4095u);
    }
    auto &registry=native_write_guards();
    // Keep the cached serial and permissions alive through the transfer using
    // the same asymmetric borrow as the ordinary write. A writer or an old
    // epoch leaves this attempt untouched for the caller's scoped fallback.
    slot->active.store(true,std::memory_order_relaxed);
    std::atomic_signal_fence(std::memory_order_seq_cst);
    const bool admitted=!registry.writer.load(std::memory_order_acquire) && cache->epoch==registry.write_epoch;
    if(admitted) {
        if(cache->serial)count_write(*cache->serial,true);
        if(size==4u)std::memmove(destination,input.data(),4u);
        else if(size==2u)std::memmove(destination,input.data(),2u);
        else std::memmove(destination,input.data(),1u);
    }
    slot->active.store(false,std::memory_order_release);
    return admitted;
}
}
bool SourceRuntimeMemory::try_callback_free_write(std::uint32_t address,std::span<const std::byte> input) noexcept {
    return try_warm_scalar_store(*this,address,input);
}
SourceRuntimeWriteSerial::SourceRuntimeWriteSerial(const SourceRuntimeMemory &memory)
    :SourceRuntimeWriteSerial(memory,Visibility::EveryStore) {}
SourceRuntimeWriteSerial::SourceRuntimeWriteSerial(const SourceRuntimeMemory &memory,Visibility visibility)
    :memory_(&memory),visibility_(visibility) {
    SourceRuntimePolicyChange admission(memory);
    const auto epoch=std::make_shared<NativeWriteGuards::WriteEpoch>();
    auto created=std::make_shared<Counters>();
    auto &registry=native_write_guards();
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
    if(!lease_ || ranges.size()>blocks_.size())return;
    std::array<Block,2> checked{};
    for(std::size_t i=0;i<ranges.size();++i) {
        const auto [address,size]=ranges[i];
        const auto extent=memory.try_write_extent(address,size);
        if(!extent)return;
        checked[i]={address,size,const_cast<std::byte*>(extent->data())};
    }
    blocks_=checked;
}
SourceRuntimeNativeWriteWindow::~SourceRuntimeNativeWriteWindow() {
    if(writes_)count_write(*serial_.counters_,dispatch_slot(native_write_guards()).owner,writes_);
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
    count_write(*serial.counters_,dispatch_slot(native_write_guards()).owner,words.size());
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
