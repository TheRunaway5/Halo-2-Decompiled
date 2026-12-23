#pragma once

#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_frame_damage_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_type_update.hpp"
#include "physics/runtime/native_tu15_frame_update_calls.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace halo2::native_frame_tick {
namespace logic=native_object_update;
namespace bridge=native_object_tick_detail;
using enum bridge::boundary::Register;

enum class Route { direct, routed, callback };
struct Service {
    std::uint32_t site{},target{};
    Route route{};
    std::uint64_t calls{},elapsed_ns{};
};
// The timer is optional even when collecting call counts. Its lifetime
// ends when the service returns or unwinds. No clock calls on normal runs.
using SampleTime=std::uint64_t (*)() noexcept;
struct ServiceTiming {
    Service *row{};
    SampleTime sample{};
    std::uint64_t start{};
    ServiceTiming()=default;
    ServiceTiming(Service *entry,SampleTime clock) noexcept
        :row(entry),sample(clock),start(row && sample?sample():0) {}
    ServiceTiming(const ServiceTiming&)=delete;
    ServiceTiming& operator=(const ServiceTiming&)=delete;
    ~ServiceTiming() {if(row && sample)row->elapsed_ns+=sample()-start;}
};
struct Counts {
    std::uint64_t updates{},moves{},late{},objects{},types{},table_views{},table_fields{};
    std::uint64_t unchanged_damage{},routed_damage{};
    std::uint64_t services{},stack_reads{},fallbacks{},residues{},refused{};
    // Counters exist only for diagnostic runs. Preserve exact TU1.5
    // targets for the type callbacks, including table rebinding.
    std::array<Service,128> boundaries{};
    std::size_t used{};
    std::uint64_t omitted{};
    SampleTime sample{};
    [[nodiscard]] ServiceTiming visit(std::uint32_t site,std::uint32_t target,Route route) noexcept {
        ++services;
        for(std::size_t i=0;i<used;++i) {
            auto& row=boundaries[i];
            if(row.site==site && row.target==target && row.route==route){++row.calls;return {&row,sample};}
        }
        if(used==boundaries.size()){++omitted;return {};}
        auto& row=boundaries[used++];
        row={site,target,route,1};
        return {&row,sample};
    }
};

// Admit a contiguous ordinary region without consuming a byte. The original
// access is still the first read. An overflowing, fragmented or unavailable
// region instead takes the existing ordered scalar reads and faults.
struct FieldBlock {
    std::uint32_t base{};
    std::span<const std::byte> bytes;
    void bind(const SourceRuntimeMemory& storage,std::uint32_t at,std::size_t size) {
        base=at;
        bytes=storage.try_read_view(at,size).value_or(std::span<const std::byte>{});
    }
    bool contains(std::uint32_t at,unsigned width) const noexcept {
        return at>=base && std::uint64_t(at-base)+width<=bytes.size();
    }
    template<unsigned width>
    bool read(std::uint32_t at,std::uint32_t& value) const noexcept {
        if(!contains(at,width))return false;
        value=0;
        std::memcpy(&value,bytes.data()+(at-base),width);
        return true;
    }
};

// One acquisition covers all ordinary datum lookups up to the next
// potentially observable write or call. The table is never kept across a callback.
// The scan still observes a callback which changes the array, a generation,
// the bit vector, its limit or the address of the next object.
struct Table {
    FieldBlock header,rows,bits;
    void reset() noexcept {*this={};}
    void resolve(const SourceRuntimeMemory& storage,std::uint32_t address,Counts* stats) {
        using Array=logic::DataArray;
        if(header.base==address && !header.bytes.empty())return;
        reset();
        header.bind(storage,address,sizeof(Array));
        if(header.bytes.empty())return;
        if(stats)++stats->table_views;
    }
    void resolve_rows(const SourceRuntimeMemory& storage,std::uint32_t data) {
        if(!rows.bytes.empty() && rows.base==data)return;
        std::uint32_t limit,stride;
        if(!header.read<4>(header.base+offsetof(logic::DataArray,first_unallocated),limit) ||
           !header.read<4>(header.base+offsetof(logic::DataArray,datum_size),stride) ||
           stride!=sizeof(logic::ObjectHeader) || !limit || limit>2048u)return;
        rows.bind(storage,data,limit*sizeof(logic::ObjectHeader));
    }
    void resolve_bits(const SourceRuntimeMemory& storage,std::uint32_t map) {
        if(!bits.bytes.empty() && bits.base==map)return;
        std::uint32_t limit;
        if(!header.read<4>(header.base+offsetof(logic::DataArray,first_unallocated),limit) ||
           !limit || limit>2048u)return;
        bits.bind(storage,map,((limit+31u)/32u)*4u);
    }
};

struct Execution {
    const Owner& owner;
    Counts *counts;
    // Populated only after the immutable World services and this bank
    // have been admitted by the phase owner.
    const SourcePhysicsWorldRuntimeServices *live{};
    const native_frame_updates::Binding *updates{};

    // These words are observable by the remaining TU1.5 services and on
    // return to the public owner. They are never used to transport arguments
    // between the native passes, recursion or type chain. The lease excludes
    // store-by-store subscribers and unknown guards, including on a rebound.
    template<std::size_t N>
    void residue(std::uint32_t at,const std::array<std::uint32_t,N>& words) const {
        if(at<owner.low || std::uint64_t(at)+sizeof(words)>owner.high)
            throw std::logic_error("TU1.5 object phase escaped its argument storage");
        if(!source_runtime_try_write_words(owner.bank,at,words,owner.serial,
                                           std::array<const void*,1>{owner.receipts})) {
            // A nested owner may have installed additional policy. Never
            // store through a saved pointer when registration has changed.
            for(std::size_t n=N;n-->0;)owner.bank.write(at+4u*n,std::as_bytes(std::span(&words[n],1)));
        }
        if(counts)++counts->residues;
    }
};

// Most integer tests in the source only determine which datum is visited.
// Recover their otherwise dead results only on a failed access. The register
// values here are the interrupted pass's live locals, never a second read of
// source memory. A child fault bypasses this path and keeps the child's ABI.
template<class Gp,class Flags>
void interrupted_access(std::uint32_t pc,Gp& g,Flags& f,std::uint32_t operand) noexcept {
    constexpr auto none=logic::none;
    switch(pc) {
    // Root count, signed loop comparisons and index masks.
    case 0xb8f60:case 0xb8f64:case 0xb8f70:case 0xb8fb8:
        if(g[ebp])f.minus(g[ebp],g[eax],4);else f.logic(g[eax],4);
        break;
    case 0xb8f7d:g[eax]=logic::handle_index(g[esi]);[[fallthrough]];
    case 0xb8f82:case 0xb8f85:case 0xb90cd:
        f.logic(logic::handle_index(g[esi]),4);break;
    case 0xb90ae:case 0xb90b4:case 0xb90b7:case 0xb90ec:
        if(g[edi])f.minus(g[edi],g[ebp],4);else f.logic(g[ebp],4);
        break;
    case 0xb90c7:g[eax]=logic::handle_index(g[esi]);f.logic(g[eax],4);break;
    // The four occupancy scans share TEST, CMP and SAR. The preceding
    // mask shift of 1 always leaves OF clear.
    case 0xb8fcc:case 0xb90fc:case 0xb919d:case 0xb91e7:f.logic(g[eax],4);break;
    case 0xb8fd7:case 0xb9103:f.minus(g[eax],g[edi],4);break;
    case 0xb91a4:case 0xb91ee:f.minus(g[eax],g[esi],4);break;
    case 0xb8ff1:case 0xb9117:case 0xb91c1:case 0xb9202:
        f.of=false;f.right(g[eax],5,4,true);break;
    case 0xb9010:case 0xb9013:case 0xb913a:case 0xb913d:
    case 0xb9224:case 0xb9227:case 0xb928a:case 0xb928d:
        f.minus(g[eax],none,4);break;
    case 0xb9143:case 0xb922d:case 0xb9293:
        f.minus(g[eax],none,4);f.product(operand,g[eax]);break;
    case 0xb901b:case 0xb901e:f.plus(g[ecx]-operand,operand,4);break;
    case 0xb9233:f.plus(g[esi]-g[edi],g[edi],4);break;
    case 0xb9150:f.logic(g[edx],4);break;
    case 0xb92a0:f.logic(g[esi],4);break;
    case 0xb9244:f.logic(g[eax]&logic::header_flags::late_update,1);break;
    case 0xb9037:case 0xb903d:case 0xb915b:case 0xb915e:f.logic(0,1);break;
    case 0xb904a:case 0xb904e:f.logic(logic::handle_index(g[edx]),4);break;
    // Object, recursive child and type-chain lookups.
    case 0xbe4b1:g[eax]=logic::handle_index(g[edi]);[[fallthrough]];
    case 0xbe4b6:f.logic(logic::handle_index(g[edi]),4);break;
    case 0xbe4bc:f.of=false;f.shift(g[esi]>>2,2,4);break;
    case 0xbe4c6:f.logic(g[eax]&logic::header_flags::awake,1);break;
    case 0xbe4df:case 0xbe4e2:case 0xbe4e5:f.logic(g[eax],1);break;
    case 0xbe50d:f.minus(g[eax],5,4);break;
    case 0xbe52d:f.logic(none,4);break;
    case 0xbe582:g[eax]=logic::handle_index(g[esi]);[[fallthrough]];
    case 0xbe587:case 0xbe58a:case 0xbe58e:f.logic(logic::handle_index(g[esi]),4);break;
    case 0xbe596:f.minus(g[esi],none,4);break;
    case 0xbe5a1:f.minus(g[eax],none,4);break;
    case 0xbe5bd:g[edi]=g[eax]*5u;f.logic(g[eax],4);break;
    case 0xbe5ed:f.logic(g[ebx],1);break;
    case 0x10dd29:case 0x10dd2d:case 0x10dd36:case 0x10dd3d:
        f.logic(logic::handle_index(g[ebp]),4);break;
    case 0x10dd51:case 0x10dd53:f.logic(g[ecx],4);break;
    case 0x10dd63:f.cf=false;f.increment(g[esi]-1u,4,false);break;
    }
}

// Reuse the established access roles and child arithmetic contracts.
// Tracing is handled by the comparison route. No instruction dispatcher
// or coverage edge scan participates in the live walk.
template<class Base>
struct Pass : Base {
    using Access=typename Base::Access;
    using Registers=typename Base::GeneralRegisters;
    Execution& context;
    Registers caller;
    Table table;
    std::uint32_t scan_operand{};

    template<class State,class... Actions>
    Pass(Execution& c,State& s,Actions&... actions)
        :Base(s,&c.owner.cursor,nullptr,actions...),context(c),caller(s.gp) {
        this->load();
        this->edges={};
    }
    void invalidate() noexcept {table.reset();}
    template<std::size_t N>
    void publish_words(const std::array<std::uint32_t,N>& words) {
        invalidate();
        this->gp[esp]-=N*4u;
        context.residue(this->gp[esp],words);
    }
    void restore_saved() {
        auto& g=this->gp;
        g[edi]=caller[edi];g[esi]=caller[esi];g[ebx]=caller[ebx];
        g[ebp]=caller[ebp];
    }
    void restore_before_clear() {
        auto& g=this->gp;
        g[edi]=caller[edi];g[esi]=caller[esi];g[ebp]=caller[ebp];
        g[esp]+=12u; // EBX is popped only after the updating flag store.
    }
    [[nodiscard]] ServiceTiming service(std::uint32_t site,std::uint32_t target,Route route=Route::direct) {
        invalidate();
        if(context.counts)return context.counts->visit(site,target,route);
        return {};
    }
    void observe_read(std::uint32_t pc,std::uint32_t at,unsigned width) {
        const auto& owner=context.owner;
        owner.cursor=pc;
        if(context.counts && at<owner.high && std::uint64_t(at)+width>owner.low)
            ++context.counts->stack_reads;
    }
    // A data fault exposes the interrupted activation, including the
    // arithmetic just before that access. Never overwrite a failed child's
    // state with its caller's saves, and never retry an observable access.
    void fault(std::uint32_t pc) noexcept {
        interrupted_access(pc,this->gp,this->flags,scan_operand);
        this->publish(pc);
    }
    std::uint32_t read_scalar(std::uint32_t pc,std::uint32_t address,unsigned width) {
        try {return physics_step_detail::r(this->s.memory,address,width);}
        catch(...) {fault(pc);throw;}
    }
    // The pass supplies validated headers and masks directly to the
    // existing TU1.5 decision logic. No view survives a loan to a child.
    std::uint32_t read(std::uint32_t pc,std::uint32_t address,unsigned width) {
        auto& owner=context.owner;
        observe_read(pc,address,width);
        using Array=logic::DataArray;
        switch(pc) {
        case 0xb8fccu:case 0xb90fcu:case 0xb919du:case 0xb91e7u:
            table.resolve(owner.bank,address-std::uint32_t(offsetof(Array,first_unallocated)),context.counts);
            break;
        }
        std::uint32_t value;
        const bool direct=width==4 ? (table.header.read<4>(address,value) ||
            table.bits.read<4>(address,value) || table.rows.read<4>(address,value)) :
            width==2 ? table.rows.read<2>(address,value) : table.rows.read<1>(address,value);
        if(!direct)value=read_scalar(pc,address,width);
        else if(context.counts)++context.counts->table_fields;
        switch(pc) {
        case 0xb8fd7u:case 0xb9103u:case 0xb91a4u:case 0xb91eeu:
            table.resolve_bits(owner.bank,value);break;
        case 0xb913au:case 0xb9224u:case 0xb928au:scan_operand=value;break;
        case 0xb9013u:scan_operand=value;[[fallthrough]];
        case 0xb913du:case 0xb9227u:case 0xb928du:
            table.resolve_rows(owner.bank,value);break;
        }
        return value;
    }
    void store(std::uint32_t pc,std::uint32_t at,unsigned width,std::uint32_t value) {
        invalidate();
        context.owner.cursor=pc;
        try {physics_step_detail::w(this->s.memory,this->s.observe,pc,at,width,value);}
        catch(...) {fault(pc);throw;}
    }
};

// Only these leaves still accept a child register context. Keep the
// original callbacks, including type-specific targets and accumulator state.
template<class State>
struct Actions {
    using Call=void(*)(State&);
    using Dispatch=void(*)(State&,std::uint32_t,std::uint32_t);
    Call update,attach,move,transform,finish,detach,release,tail;
    Call timers,types,lights,cluster;
    Dispatch dispatch;
};

namespace callback_input {
using namespace native_type_update;
inline native_type_update::Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    struct Totals : native_type_update::Counts {
        ~Totals() {
            std::fprintf(stderr,"Native type objects: calls=%llu posted=%llu routed=%llu machines=%llu deaths=%llu devices=%llu "
                "declined=%llu missed=%llu stores=%llu\n",calls,posted,routed,machines,deaths,devices,declined,missed,2ull*posted);
        }
    };
    thread_local Totals totals;
    return &totals;
}

inline bool reference(Word target) {
    static const bool both=[]{
        for(const auto *key:{"HALO2_REFERENCE_TYPE_UPDATE_OBJECTS","HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_OBJECT_TICK","HALO2_VERIFY_OBJECT_TICK","HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS","HALO2_REFERENCE_LITERAL_INSTRUCTIONS","HALO2_INSTRUCTION_CENSUS"})
            if(const auto *p=std::getenv(key);p && *p)return true;
        return false;
    }();
    static const bool devices=[]{
        for(const auto *key:{"HALO2_REFERENCE_DEVICE_UPDATE","HALO2_VERIFY_DEVICE_UPDATE"})
            if(const auto *p=std::getenv(key);p && *p)return true;
        return false;
    }();
    static const bool deaths=[]{
        const auto *p=std::getenv("HALO2_REFERENCE_DEATH_CYCLE_OPENING");
        return p && *p;
    }();
    return both || (target==death?deaths:devices);
}

template<class State>
bool post(const Execution &execution,State &s,Word top,Word target,Word object) {
    const auto &owner=execution.owner;
    const auto *live=execution.live;
    const auto *pc=s.immutable_cursor.cursor;
    if(!live || &s.services!=live || !pc || pc->position!=&owner.cursor || owner.cursor!=0x10dd53u ||
       (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
       Pending::current || reference(target) || s.observe || s.active_mmx || s.fp.count || (s.other_flags&0x400u) ||
       s.image!=SourcePhysicsContactImage::TitleUpdate15 || &s.memory!=&owner.bank ||
       !live->required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(*live) ||
       source_physics_entry_observers().contains(&owner.bank) || !owner.receipts || !owner.unwatched ||
       top<8u || (top&3u) || top-8u<owner.low || top>owner.high || !owner.unwatched(owner.receipts,top-8u,8u) ||
       !owner.bank.direct_page(top-8u,8u))return false;
    return SourceRuntimeNativeWriteLease::try_push_call_pair(owner.bank,top,owner.cursor,
        {push_site,object},{call_site,continuation},owner.serial);
}
} // namespace callback_input

template<class S>
using TypesBase=bridge::TypeUpdates<S,typename Actions<S>::Dispatch>;

template<class S>
struct Types final : Pass<TypesBase<S>> {
    using Base=TypesBase<S>;
    using Access=typename Base::Access;
    using Pass<Base>::gp;
    using Pass<Base>::caller;
    const std::uint32_t object;
    FieldBlock chain;
    Types(Execution& c,S& state,Actions<S>& actions,std::uint32_t handle)
        :Pass<Base>(c,state,actions.dispatch),object(handle){}
    std::uint32_t handle() {
        this->publish_words(std::array{gp[ebp],gp[ebx]});
        gp[ebp]=object;
        gp[eax]=logic::handle_index(object)*3u;
        return object;
    }
    std::uint32_t instruction(Access a,std::uint32_t at) {
        if(a==Access::definition) {
            this->publish_words(std::array{gp[edi],gp[esi]});
            return 0x10dd36u;
        }
        return Base::instruction(a,at);
    }
    std::uint32_t read(std::uint32_t pc,std::uint32_t at,unsigned size) {
        if(pc==0x10dd3du || pc==0x10dd51u || pc==0x10dd63u) {
            auto& owner=this->context.owner;
            this->observe_read(pc,at,size);
            std::uint32_t value;
            if(!chain.read<4>(at,value)) {
                chain.bind(owner.bank,at,8u);
                if(!chain.read<4>(at,value))return this->read_scalar(pc,at,size);
            }
            return value;
        }
        return Pass<Base>::read(pc,at,size);
    }
    std::uint8_t callback_result(std::uint32_t callback,logic::type_updates::ChainWalk& walk) {
        namespace input=native_type_update;
        if(callback!=input::machine && callback!=input::death && callback!=input::device)
            return Base::type_update(callback,walk);
        auto *counts=callback_input::metrics();
        if(counts)++counts->calls;
        // Mirror TypeUpdates::type_update up to its first observable write.
        // The current handle and chain may have been changed by a prior child.
        gp[ebp]=walk.handle;gp[edi]=walk.definition;gp[esi]=walk.position;
        bridge::set_low_byte(gp[ebx],walk.changed);
        this->test32(callback);
        auto &context=this->context;
        if(gp[eax]!=callback || !callback_input::post(context,this->s,gp[esp],callback,walk.handle)) {
            if(counts)++counts->declined;
            return Base::type_update(callback,walk);
        }
        gp[esp]-=8u;
        input::Pending pending(context.owner.bank,*context.live,context.owner.cursor,callback,gp[esp],walk.handle,counts);
        this->enter(callback,[&](S &s) {
            if(!native_frame_updates::invoke(context.updates,context.owner,*context.live,s,callback))
                this->dispatch(s,callback,input::call_site);
        });
        walk.handle=gp[ebp];walk.definition=gp[edi];walk.position=gp[esi];walk.changed=std::uint8_t(gp[ebx]);
        return std::uint8_t(gp[eax]);
    }
    std::uint8_t type_update(std::uint32_t callback,logic::type_updates::ChainWalk& walk) {
        const auto timing=this->service(0x10dd5bu,callback,Route::callback);chain={};
        const auto result=callback_result(callback,walk);
        bridge::set_low_byte(gp[ebx],gp[ebx]|result);
        return result;
    }
    std::uint8_t run() {
        if(this->context.counts)++this->context.counts->types;
        bridge::Memory<Types> memory{*this};
        const auto changed=logic::type_updates::run(memory,*this);
        this->test32(gp[ecx]);
        this->restore_saved();
        bridge::set_low_byte(gp[eax],changed);
        gp[esp]=caller[esp]+8u;
        this->publish(0x10dd7bu);
        return changed;
    }
};

template<class S> using Call=typename Actions<S>::Call;
template<class S> using ObjectBase=bridge::ObjectUpdate<S,typename Actions<S>::Dispatch,
    Call<S>,Call<S>,Call<S>,Call<S>,Call<S>>;

template<class S>
struct Object final : Pass<ObjectBase<S>> {
    using Base=ObjectBase<S>;
    using Access=typename Base::Access;
    using Update=logic::object_update::Update;
    using Pass<Base>::gp;
    using Pass<Base>::caller;
    using Pass<Base>::context;
    Actions<S>& actions;
    const std::uint32_t id,continuation;
    const bool argument_written;
    std::uint32_t row{};
    Object(Execution& c,S& s,Actions<S>& a,std::uint32_t object,std::uint32_t next,bool slot)
        :Pass<Base>(c,s,a.dispatch,a.timers,a.types,a.lights,a.update,a.cluster),
         actions(a),id(object),continuation(next),argument_written(slot){}

    std::uint32_t handle() {
        // C++ owns the incoming datum. Keep the exact saved words in the
        // compatibility area, including the partial prefix on a DATA fault.
        gp[esp]-=12u;
        if(argument_written)
            context.residue(gp[esp],std::array{gp[edi],gp[esi],gp[ebx],continuation});
        else context.residue(gp[esp],std::array{gp[edi],gp[esi],gp[ebx],continuation,id});
        gp[edi]=id;gp[esi]=logic::handle_index(id)*3u;
        return id;
    }
    void keep_header(std::uint32_t header) {
        row=header;
        this->store(0xbe4c6u,caller[esp]+4u,4,header);
    }
    std::uint32_t header(){return gp[ecx]=row;}
    void loaded(Access a,std::uint32_t at,std::uint32_t value) {
        Base::loaded(a,at,value);
        // A path without a callback keeps the comparison flags through
        // the next lookup. A real callback replaces them at its boundary.
        switch(a) {
        case Access::parent_flags:if(!(gp[edx]&1u))this->test8(0);break;
        case Access::mode:
            if(bridge::si(gp[eax])<4)this->compare32(gp[eax],4u);
            else if(bridge::si(gp[eax])>5)this->compare32(gp[eax],5u);
            break;
        case Access::mode_flags:if(!(value&1u))this->test8(0);break;
        case Access::first_child:bridge::set_low_byte(gp[ebx],gp[ebx]|gp[eax]);break;
        case Access::cluster:if(value==logic::none)this->compare32(value,logic::none);break;
        case Access::cluster_flags:this->test8(gp[ecx]&1u);break;
        default:break;
        }
    }
    std::uint32_t instruction(Access a,std::uint32_t at) {
        if(a==Access::object) {
            bridge::set_low_byte(gp[eax],gp[eax]&~logic::header_flags::moved);
            this->publish_words(std::array{gp[ebp]});
            return 0xbe4dfu;
        }
        return Base::instruction(a,at);
    }
    std::uint8_t type_updates(Update& update) {
        this->keep_rest(update);
        this->publish_words(std::array{0xbe554u,update.handle});
        auto& s=this->s;s.gp=gp;s.flags=this->flags;
        const auto changed=Types<S>(context,s,actions,update.handle).run();
        gp=s.gp;this->flags=s.flags;
        this->take(update,nullptr);
        return changed;
    }
    template<class Parent>
    static std::uint8_t invoke(Parent& parent,Actions<S>& actions,std::uint32_t id,
                               std::uint32_t next,bool slot=false) {
        auto& ctx=parent.context;
        parent.invalidate();
        // The original owns unusually deep hierarchies or a child that
        // moved outside this pass's admitted caller region.
        if(parent.gp[esp]<ctx.owner.low+64u || parent.gp[esp]>ctx.owner.high-4u) {
            if(ctx.counts)++ctx.counts->fallbacks;
            if(!slot)parent.push(next-6u,id);
            parent.call(next-5u,next,0xbe4a0u,actions.update);
            return std::uint8_t(parent.gp[eax]);
        }
        auto& state=parent.s;
        state.gp=parent.gp;state.flags=parent.flags;
        state.gp[esp]-=slot?4u:8u;
        const auto result=Object(ctx,state,actions,id,next,slot).run();
        parent.gp=state.gp;parent.flags=state.flags;
        return result;
    }
    std::uint8_t update_child(Update& update) {
        this->keep(update,update.child);
        this->compare32(update.child,logic::none);
        const auto changed=invoke(*this,actions,update.child,0xbe576u);
        this->take(update,&update.child);
        bridge::set_low_byte(gp[ebx],gp[ebx]|changed);
        return changed;
    }
    void parent_update(Update& update){const auto timing=this->service(0xbe4f5u,0xbda50u,Route::routed);Base::parent_update(update);}
    void mode_update(Update& update){const auto timing=this->service(0xbe518u,0xb37a0u,Route::routed);Base::mode_update(update);}
    std::uint8_t timers(Update& u,std::uint32_t block){const auto timing=this->service(0xbe547u,0x1d5790u);return Base::timers(u,block);}
    std::uint8_t damage(Update& u) {
        this->invalidate();
        auto *stats=context.counts;
        const auto start=stats && stats->sample?stats->sample():0;
        bool populated{};
        const bool direct=damage::unchanged(context.owner,context.live,this->s,gp,this->flags,u,&populated);
        auto timing=stats?stats->visit(0xbe557u,0xd8330u,direct?Route::direct:Route::routed):ServiceTiming{};
        timing.start=start;
        if(direct) {
            if(stats)++stats->unchanged_damage;
            return 0;
        }
        if(stats)++stats->routed_damage;
        auto *counts=populated?damage::metrics():nullptr;
        if(counts)++counts->calls;
        if(!populated || !damage::eligible(context.owner,*context.live,this->s,gp[esp]))
            return Base::damage(u);
        // Keep the caller's original writes and flags. A write observer
        // may stop here or replace the handle before the typed offer.
        this->push(0xbe554u,gp[edi]);
        this->keep_rest(u);
        this->test8(u.changed);
        this->push(0xbe557u,0xbe55cu);
        damage::Offer offered{context.owner,*context.live,gp[esp],u.handle,u.object,counts};
        this->enter(0xd8330u,[&](S &s) {
            if(!native_frame_updates::invoke(context.updates,context.owner,*context.live,s,0xd8330u))
                this->dispatch(s,0xd8330u,0xbe557u);
        });
        this->take(u,nullptr);
        return std::uint8_t(gp[eax]);
    }
    std::uint8_t node_lights(Update& u){const auto timing=this->service(0xbe55fu,0xc0910u);return Base::node_lights(u);}
    void cluster_update(Update& u,std::uint32_t block){const auto timing=this->service(0xbe5c5u,0x1d6fb0u);Base::cluster_update(u,block);}

    std::uint8_t run() {
        if(context.counts)++context.counts->objects;
        bridge::Memory<Object> memory{*this};
        const auto result=logic::object_update::run(memory,*this);
        using enum logic::object_update::Exit;
        std::uint32_t end;
        switch(result.exit) {
        case asleep:this->test8(gp[eax]&logic::header_flags::awake);end=0xbe607u;break;
        case held:this->test8(gp[eax]&logic::header_flags::held);end=0xbe4d9u;break;
        case counting_down:end=0xbe5e2u;break;
        case updated:
            if(result.changed)this->test8(result.changed);
            end=0xbe5ffu;break;
        default:throw std::logic_error("Unknown TU1.5 object result");
        }
        this->restore_saved();
        bridge::set_low_byte(gp[eax],result.changed);
        gp[esp]=caller[esp]+8u;
        this->publish(end);
        return result.changed;
    }
};

template<class T,unsigned mask>
struct ScanMemory : bridge::Memory<T> {
    // The loop has already missed this bit. Only ordinary, fully borrowed
    // bitmap words can skip their remaining zeroes. Leave the final TEST's
    // index and mask live, even when the scan ends inside a partial word.
    bool skip_clear(std::uint32_t& index,std::uint32_t limit,std::uint32_t word) const {
        auto& pass=this->b;
        const auto& bits=pass.table.bits;
        if(&pass.s.memory!=&pass.context.owner.bank ||
           bits.base!=pass.gp[edx] || index>=bits.bytes.size()*8u)return false;
        const auto next=(index&~31u)+std::countr_zero(word&(~0u<<(index&31u)));
        const bool found=next<limit && (index>>5)==(next>>5);
        index=found?next:std::min(limit,next)-1u;
        pass.gp[eax]=index;
        pass.gp[mask]=1u<<(index&31u);
        return found;
    }
};

template<class S> using UpdateBase=bridge::UpdatePass<S,Call<S>,Call<S>>;
template<class S>
struct Update final : Pass<UpdateBase<S>> {
    using Base=UpdateBase<S>;
    using Access=typename Base::Access;
    using Walk=logic::update_pass::RootWalk;
    using Pass<Base>::gp;
    using Pass<Base>::caller;
    Actions<S>& actions;
    std::uint32_t count{};
    Update(Execution& c,S& s,Actions<S>& a):Pass<Base>(c,s,a.update,a.attach),actions(a){}
    std::uint32_t instruction(Access a,std::uint32_t at) {
        if(a==Access::root_count) {
            this->publish_words(std::array{gp[ebp],gp[ebx]});
            gp[ebx]=gp[eax]+offsetof(logic::PlayerRoots,handles);
            return 0xb8f54u;
        }
        if(a==Access::updating_clear) {
            this->restore_before_clear();
            return this->exit_pc(0xb9073u,0xb9083u,0xb9004u);
        }
        return Base::instruction(a,at);
    }
    void keep_root_count(std::uint32_t n) {
        count=n;gp[ebp]=0;
        this->publish_words(std::array{gp[edi],gp[esi]});
        this->store(0xb8f60u,caller[esp]-4u,4,n);
    }
    std::uint32_t root_count() {
        gp[eax]=count;
        this->compare32(++gp[ebp],count);
        return count;
    }
    void update_root(Walk& walk) {
        this->keep(walk);
        this->test8(gp[eax]&logic::header_flags::late_update);
        Object<S>::invoke(*this,actions,walk.handle,0xb8f9eu);
        this->take(walk);
    }
    void attach_root(Walk& walk) {
        const auto timing=this->service(0xb8faau,0x10e630u);
        Base::attach_root(walk);
    }
    void update_object(std::uint32_t id,logic::ObjectScan& scan) {
        gp[esi]=scan.array;gp[edi]=scan.index;gp[edx]=id;
        this->test8(gp[ecx]&1u);
        Object<S>::invoke(*this,actions,id,0xb9066u);
        scan.array=gp[esi];scan.index=gp[edi];
    }
    void run() {
        if(this->context.counts)++this->context.counts->updates;
        this->publish_words(std::array{gp[ecx]});
        ScanMemory<Update,ebx> memory{{*this}};
        logic::update_pass::run(memory,*this);
        gp[ebx]=caller[ebx];gp[ecx]=count;gp[esp]=caller[esp]+4u;
        this->publish(this->exit_pc(0xb9079u,0xb9089u,0xb900au));
    }
};

template<class S> using MoveBase=bridge::MovePass<S,Call<S>,Call<S>,Call<S>>;
template<class S>
struct Move final : Pass<MoveBase<S>> {
    using Base=MoveBase<S>;
    using Access=typename Base::Access;
    using Walk=logic::move_pass::RootWalk;
    using Pass<Base>::gp;
    using Pass<Base>::caller;
    Move(Execution& c,S& s,Actions<S>& a):Pass<Base>(c,s,a.move,a.transform,a.finish){}
    std::uint32_t instruction(Access a,std::uint32_t at) {
        switch(a) {
        case Access::root_count:
            this->publish_words(std::array{gp[ebp],gp[ebx]});return 0xb9097u;
        case Access::state:
            this->publish_words(std::array{gp[edi],gp[esi]});
            gp[ebx]=gp[eax]+offsetof(logic::PlayerRoots,handles);
            return 0xb90a5u;
        case Access::root_handle:gp[edi]=(at-gp[ebx])/4u;return 0xb90b4u;
        case Access::scan_table:
            if(bridge::si(gp[ebp])>0)++gp[edi];
            return 0xb90ecu;
        case Access::updating_clear:
            this->restore_before_clear();return 0xb912fu;
        default:return Base::instruction(a,at);
        }
    }
    void move_root(Walk& walk){const auto timing=this->service(0xb90d9u,0xbe850u);Base::move_root(walk);}
    void transform_root(Walk& walk){const auto timing=this->service(0xb90e2u,0x10e710u);Base::transform_root(walk);}
    void move_object(std::uint32_t id,logic::ObjectScan& scan){const auto timing=this->service(0xb916du,0xbe850u);Base::move_object(id,scan);}
    void finish(){const auto timing=this->service(0xb9121u,0x102910u);Base::finish();}
    void run() {
        if(this->context.counts)++this->context.counts->moves;
        ScanMemory<Move,ebx> memory{{*this}};
        logic::move_pass::run(memory,*this);
        gp[ebx]=caller[ebx];gp[esp]=caller[esp]+4u;
        this->publish(0xb9134u);
    }
};

template<class S> using LateBase=bridge::LatePass<S,Call<S>,Call<S>,Call<S>,Call<S>,Call<S>,Call<S>>;
template<class S>
struct Late final : Pass<LateBase<S>> {
    using Base=LateBase<S>;
    using Access=typename Base::Access;
    using Pass<Base>::gp;
    using Pass<Base>::caller;
    Actions<S>& actions;
    Late(Execution& c,S& s,Actions<S>& a)
        :Pass<Base>(c,s,a.update,a.move,a.finish,a.detach,a.release,a.tail),actions(a){}
    void store(std::uint32_t pc,std::uint32_t at,unsigned width,std::uint32_t value) {
        auto& owner=this->context.owner;
        const auto& table=this->table;
        // Each occupied row clears held, even if it was already clear. The
        // concrete bank's callback-free store updates this backing in place
        // under its current policy and still counts the write. A callback
        // could replace the entire table, so drop all spans before fallback.
        if(pc==0xb9244u && width==1 && !this->s.observe && &this->s.memory==&owner.bank &&
           table.rows.contains(at,1) && !table.header.contains(at,1) && !table.bits.contains(at,1)) {
            owner.cursor=pc;
            const std::byte flags{std::uint8_t(value)};
            if(owner.bank.try_callback_free_write(at,std::span(&flags,1)))return;
        }
        Pass<Base>::store(pc,at,width,value);
    }
    std::uint32_t instruction(Access a,std::uint32_t at) {
        switch(a) {
        case Access::scan_table:
            this->publish_words(std::array{gp[ebp],gp[ebx]});return 0xb9187u;
        case Access::updating_set:
            this->publish_words(std::array{gp[edi],gp[esi]});return 0xb918fu;
        case Access::late_clear:
            bridge::set_low_byte(gp[eax],gp[eax]&~logic::header_flags::late_update);
            this->test8(gp[eax]);
            this->publish_words(std::array{gp[edi]});return 0xb9268u;
        case Access::updating_clear:
            this->restore_before_clear();return 0xb9215u;
        default:return Base::instruction(a,at);
        }
    }
    void update_object(logic::late_pass::LateScan& scan) {
        this->keep(scan);
        Object<S>::invoke(*this,actions,scan.handle,0xb9270u,true);
        this->take(scan);
    }
    void move_object(logic::late_pass::LateScan& scan){const auto timing=this->service(0xb927bu,0xbe850u);Base::move_object(scan);}
    void finish_updates(){const auto timing=this->service(0xb91cbu,0x102910u);Base::finish_updates();}
    void detach_object(logic::late_pass::DeleteScan& scan){const auto timing=this->service(0xb92adu,0xba3e0u);Base::detach_object(scan);}
    void release_object(logic::late_pass::DeleteScan& scan){const auto timing=this->service(0xb92b5u,0xba490u);Base::release_object(scan);}
    void finish() {
        gp[ebx]=caller[ebx];gp[esp]=caller[esp];
        this->context.owner.cursor=0xb921au;
        const auto timing=this->service(0xb921au,0xc13b0u);
        this->enter(0xc13b0u,actions.tail);
    }
    void run() {
        if(this->context.counts)++this->context.counts->late;
        ScanMemory<Late,edi> memory{{*this}};
        logic::late_pass::run(memory,*this);
    }
};

template<class S>
void execute(Execution& context,Phase phase,S& s,Actions<S>& actions) {
    switch(phase) {
    case Phase::update:return Update<S>(context,s,actions).run();
    case Phase::move:return Move<S>(context,s,actions).run();
    case Phase::late:return Late<S>(context,s,actions).run();
    }
    throw std::logic_error("Unknown TU1.5 object phase");
}
} // namespace halo2::native_frame_tick
