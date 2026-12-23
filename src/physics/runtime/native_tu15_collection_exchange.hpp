#pragma once
// The live 304350 owner can admit a bounded record exchange between child
// calls. Standalone bridges and observed calls retain ordinary bank accesses.
#include "halo2/physics_contact_runtime.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "physics/runtime/native_tu15_world_leaves_systems.hpp"
#include "physics/runtime/native_tu15_collection_update.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_collection_exchange {

inline bool reference_inputs() {
    static const bool reference=std::getenv("HALO2_REFERENCE_COLLECTION_INPUTS") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_PHYSICS_WORLD_LEAVES") ||
        std::getenv("HALO2_VERIFY_PHYSICS_WORLD_LEAVES");
    return reference;
}

inline bool reference() {
    static const bool value=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_COLLECTION_EXCHANGE");return p && *p;
    }();
    return value;
}

// The record's last field is the byte at +7d. Require ordinary, complete
// pages for every operand. The two written records must be at most a page
// apart, so the window cannot dirty an intervening, untouched page.
using Record=native_world_leaves::contact_record::ContactRecord;
inline constexpr std::uint32_t record_bytes=offsetof(Record,byte_7d)+1;
inline bool available(const SourcePhysicsContactMemory &bank,std::uint32_t first,std::uint32_t best,
                      std::uint32_t key,std::uint32_t offset) noexcept {
    if(std::endian::native!=std::endian::little || (first&15u) || best<first ||
       ((best-first)&0x7fu) || best-first>=4096u)return false;
    const auto writable=[&](auto at,auto size) {
        const auto *page=bank.direct_page(at,size);return page && page->writable;
    };
    return writable(first,record_bytes) && writable(best,record_bytes) &&
           writable(key,6u) && bank.direct_page(offset,4u);
}

// On the no-growth edge of 303EE0, the 304350 frame S owns the array
// header at S+110h and all call scratch down to S-A8h. The local record
// starts at S-90h. A resize must go through the real reserve owner.
struct Append {
    std::uint32_t data,index,record;
    std::array<SourceRuntimeNativeWriteRange,2> ranges;
};
inline std::optional<Append> plan_append(const SourcePhysicsContactMemory &bank,std::uint32_t base) {
    using namespace native_world_leaves::contact_array;
    constexpr std::uint32_t scratch=0xa8u,header=0x110u,extent=scratch+header+sizeof(HavokArray);
    if(std::endian::native!=std::endian::little || (base&15u) || base<scratch)return {};
    const auto begin=base-scratch;
    const auto *frame=bank.direct_page(begin,extent);
    if(!frame || !frame->writable)return {};
    const auto array=base+header;
    const auto count=physics_step_detail::r(bank,array+offsetof(HavokArray,size));
    const auto capacity=physics_step_detail::r(bank,array+offsetof(HavokArray,capacity_and_flags))&capacity_mask;
    if(count>=capacity)return {};
    const auto data=physics_step_detail::r(bank,array+offsetof(HavokArray,data));
    const auto address=std::uint64_t(data)+std::uint64_t(count)*sizeof(Record);
    if((data&15u) || address>0xffffffffu)return {};
    const auto record=std::uint32_t(address);
    const auto *page=bank.direct_page(record,record_bytes);
    if(!page || !page->writable)return {};
    // Scratch stores and the record copy cannot change the saved registers
    // or array inputs through an alias in the underlying retained storage.
    const auto frame_start=reinterpret_cast<std::uintptr_t>(frame->bytes+(begin&4095u));
    const auto record_start=reinterpret_cast<std::uintptr_t>(page->bytes+(record&4095u));
    if(frame_start<record_start+record_bytes && record_start<frame_start+extent)return {};
    return Append{data,count,record,{{{begin,extent},{record,record_bytes}}}};
}

class Scope {
public:
    // The vehicle queries share only the bounded 309940 traversal. They
    // do not own 304350's record array, append scratch or segment calls.
    enum class Access { collection, traversal };
    // Only an owner with the TU1.5 World self-call may supply the nested
    // traversal directly. Arbitrary caller callbacks remain observable.
    enum class TraversalCalls { routed, world };
private:
    using Ranges=std::span<const SourceRuntimeNativeWriteRange>;
    using Run=void(*)(void *,SourceRuntimeNativeWriteWindow &);
    // Instantiate the runtime window only in the live owner. Reference
    // harnesses also use the world leaves without linking a live bank.
    template<class Receipts>
    static bool admit(const Scope &scope,Ranges ranges,void *context,Run run) {
        const auto &receipts=*static_cast<const Receipts *>(scope.receipts_);
        for(const auto &range:ranges)if(receipts.anchors(range.address,range.bytes))return false;
        SourceRuntimeNativeWriteWindow window(scope.bank_,ranges,scope.serial_,std::array{scope.receipts_});
        if(!window)return false;
        run(context,window);
        return true;
    }
    struct Stats {
        std::uint64_t roots{},attempts{},exchanges{},appends{};
        unsigned long long updates{},direct{},policy{},layout{},guarded{};
        ~Stats() {
            if(updates)std::fprintf(stderr,
                "Native collection update: calls=%llu direct=%llu policy=%llu layout=%llu guarded=%llu "
                "arguments=%llu fields=%llu stores=%llu\n",
                updates,direct,policy,layout,guarded,3*direct,4*direct,9*direct);
            if(roots)std::fprintf(stderr,"native collection 304350 roots=%llu attempts=%llu exchanges=%llu appends=%llu\n",
                (unsigned long long)roots,(unsigned long long)attempts,(unsigned long long)exchanges,
                (unsigned long long)appends);
        }
    };
    static Stats *stats() {
        static const bool enabled=[] {
            const auto *p=std::getenv("HALO2_NATIVE_COLLECTION_STATS");return p && *p;
        }();
        if(!enabled)return nullptr;
        static thread_local Stats value;return &value;
    }
    inline static thread_local const Scope *current_{};
    const Scope *previous_{current_};
    SourceRuntimeMemory &bank_;
    const SourceRuntimeWriteSerial &serial_;
    const SourcePhysicsContactRuntimeServices &services_;
    const void *receipts_;
    bool (*admit_)(const Scope &,Ranges,void *,Run);
    const Access access_;
    const TraversalCalls traversal_calls_;
    Stats *stats_;
    mutable const NativeTu15CollectionInputs *pending_{};
public:
    template<class Receipts>
    Scope(SourceRuntimeMemory &bank,const SourceRuntimeWriteSerial &serial,
          const SourcePhysicsContactRuntimeServices &services,const Receipts &receipts,
          Access access=Access::collection,TraversalCalls calls=TraversalCalls::routed)
        :bank_(bank),serial_(serial),services_(services),receipts_(&receipts),admit_(admit<Receipts>),
         access_(access),traversal_calls_(calls),stats_(access==Access::collection?stats():nullptr) {
        current_=this;
        if(stats_)++stats_->roots;
    }
    ~Scope(){current_=previous_;}
    Scope(const Scope &)=delete;
    Scope &operator=(const Scope &)=delete;
    bool world_traversal()const noexcept{return traversal_calls_==TraversalCalls::world;}

    // Whole child owners have already authenticated their physical TU1.5 PCs.
    // Revalidate the cursor and enclosing call here, after any intervening
    // synchronous child or service may have changed the observation policy.
    template<class State> static const Scope *for_child(State &s,Access child=Access::collection) {
        const auto *scope=current_;
        if(!scope || (scope->access_==Access::traversal && child!=Access::traversal) ||
           &s.memory!=&scope->bank_ || &s.services!=&scope->services_ ||
           !s.selected_observation_pcs || s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
           !s.literal_service_sites || s.observe || s.active_mmx)return nullptr;
        const auto *cursor=s.live_instruction_cursor();
        if(!cursor || !s.has_literal_service_sites(*cursor) ||
           (cursor->first_trace && *cursor->first_trace) ||
           (cursor->second_trace && *cursor->second_trace))return nullptr;
        return scope;
    }
    template<class Port> static const Scope *active(Port &port,bool count=true) {
        const auto *scope=current_;
        if(!scope || scope->access_!=Access::collection)return nullptr;
        if(count && scope->stats_)++scope->stats_->attempts;
        auto &s=port.s;
        const auto *cursor=s.live_instruction_cursor();
        if(&s.memory!=&scope->bank_ || &s.services!=&scope->services_ || port.trace || s.observe ||
           !cursor || !s.literal_service_sites || !port.publication.remapped.empty() ||
           port.publication.cursor!=cursor->position ||
           (cursor->first_trace && *cursor->first_trace) || (cursor->second_trace && *cursor->second_trace) ||
           s.active_mmx)return nullptr;
        return scope;
    }
    void bind(const NativeTu15CollectionInputs &a) { pending_=&a; }

    template<class Port>
    static const NativeTu15CollectionInputs *prepare_update(Port &port,std::uint32_t frame,
        const native_world_leaves::collection_agent::Locals &local) {
        const auto *scope=current_;
        if(!scope || !scope->pending_)return nullptr;
        const auto *a=scope->pending_;
        scope->pending_=nullptr; // never reused by a recursive child
        auto *stats=scope->stats_;
        if(stats)++stats->updates;
        if(!scope->world_traversal() || !active(port,false) || port.s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
           port.gp[4]!=frame || a->receiver!=port.gp[6]) {
            if(stats)++stats->policy;
            return nullptr;
        }
        const auto update=setup::prepare(scope->bank_,*a,frame,local);
        if(!update) {
            if(stats)++stats->layout;
            return nullptr;
        }
        if(!scope->run(update->ranges,[&](auto &window){update->write(window,*a);})) {
            if(stats)++stats->guarded;
            return nullptr;
        }
        if(stats)++stats->direct;
        return a;
    }
    template<class Action> bool run(Ranges ranges,Action action) const {
        return admit_(*this,ranges,&action,[](void *context,SourceRuntimeNativeWriteWindow &window) {
            (*static_cast<Action *>(context))(window);
        });
    }
    template<class Port,class Action>
    static void exchange(Port &port,std::uint32_t first,std::uint32_t best,
                         std::uint32_t key,std::uint32_t offset,Action action) {
        const auto *scope=active(port);
        if(!scope || port.s.fp.count!=1u || !available(port.s.memory,first,best,key,offset))return;
        const std::array<SourceRuntimeNativeWriteRange,2> ranges{{{first,best-first+record_bytes},{key,6u}}};
        if(scope->run(ranges,action) && scope->stats_)++scope->stats_->exchanges;
    }
    template<class Port,class Action>
    static bool append(Port &port,std::uint32_t base,Action action) {
        const auto *scope=active(port);
        if(!scope)return false;
        const auto plan=plan_append(port.s.memory,base);
        if(!plan || !scope->run(plan->ranges,[&](auto &window){action(window,*plan);}))return false;
        if(scope->stats_)++scope->stats_->appends;
        return true;
    }
};

// Use the same field order, including self-exchanges and the two halves of
// each MOVAPS. Nothing may invoke a service or an ordinary store in this block.
template<class Window> struct Port {
    const SourcePhysicsContactMemory &bank;
    Window &window;
    template<class T> T load(std::uint32_t address,unsigned width) const {
        const auto *page=bank.direct_page(address,width);
        if(!page)throw std::logic_error("304350 exchange read escaped its admitted pages");
        T value{};
        std::memcpy(&value,page->bytes+(address&4095u),width);
        return value;
    }
    std::uint32_t read(std::uint32_t,std::uint32_t address,unsigned width) const {
        return load<std::uint32_t>(address,width);
    }
    __m128 read_vector(std::uint32_t,std::uint32_t address) const {
        return load<__m128>(address,16);
    }
    void store(std::uint32_t,std::uint32_t address,unsigned width,std::uint64_t value) {
        if(!window.store(address,std::as_bytes(std::span(&value,1)).first(width)))
            throw std::logic_error("304350 exchange store escaped its admitted window");
    }
    void store_vector(std::uint32_t pc,std::uint32_t address,__m128 value) {
        const auto halves=std::bit_cast<std::array<std::uint64_t,2>>(value);
        store(pc,address,8,halves[0]);store(pc,address+8u,8,halves[1]);
    }
};
} // namespace halo2::native_collection_exchange
