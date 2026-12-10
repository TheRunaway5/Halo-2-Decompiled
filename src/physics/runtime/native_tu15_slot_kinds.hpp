#pragma once
// Boundary adapter for the slot kinds, entered at 106230
// (native_tu15_slot_kinds_systems.hpp). Its callers keep the original ABI,
// which the adapter owns: EAX the handle; AL the result; EDI saved, ESI
// once the slots are walked; ECX the last kind, EDX the slot countdown; the
// flags of the last instruction that sets them; RET. Each access publishes
// its original instruction.
// HALO2_REFERENCE_SLOT_KINDS=1 restores the translated body.
// HALO2_VERIFY_SLOT_KINDS=1 records the native run and replays the
// unmodified translated body against it, as in native_tu15_object_tick.hpp.
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_slot_kinds_systems.hpp"

namespace halo2::native_slot_kinds_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
namespace logic=halo2::native_slot_kinds;
inline bool reference_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_REFERENCE_SLOT_KINDS");return p && *p;}();
    return value;
}
inline bool verify_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_VERIFY_SLOT_KINDS");return p && *p;}();
    return value;
}
inline std::atomic<std::uint64_t> &coverage(){static std::atomic<std::uint64_t> value{0};return value;}
struct VerifySummary : native_object_tick_detail::Tally {
    std::atomic<std::uint64_t> calls{};
    ~VerifySummary() {
        if(calls)std::fprintf(stderr,"Slot kinds verify: %llu calls; %llu ordered accesses (%llu stores) identical, "
            "coverage %llx\n",(unsigned long long)calls.load(),(unsigned long long)accesses.load(),
            (unsigned long long)stores.load(),(unsigned long long)coverage().load());
    }
};
inline VerifySummary &summary(){static VerifySummary value;return value;}
enum Branch : unsigned {no_slots, active_kind, conditional_kind, other_kind, branch_count};
template<class State,bool PublishInstructions=false,bool LiteralCallbacks=true>
struct Kinds : Port<State,PublishInstructions,LiteralCallbacks> {
    using Access=logic::slot_kinds::Access;
    bool walked{};
    Kinds(State &s,std::uint32_t *c,Trace<State> *t)
        : Port<State,PublishInstructions,LiteralCallbacks>(s,c,t,{}){}
    void observe_instruction(std::uint32_t pc) {
        if constexpr(PublishInstructions)this->at(pc);
    }
    std::uint32_t instruction(Access a,std::uint32_t) {
        auto &gp=this->gp;
        using enum Access;
        switch(a) {
        case object_table:return 0x106230u;
        case object_datums:return 0x106236u;
        case object_address:
            observe_instruction(0x106239u);gp[eax]=this->flags.logic(gp[eax]&0xffffu,4);
            observe_instruction(0x10623eu);gp[eax]*=3u;
            return 0x106241u;
        case object_tag:return 0x106245u;
        case instances:return 0x106247u;
        case tag:
            observe_instruction(0x10624du);gp[eax]=this->flags.logic(gp[eax]&0xffffu,4);
            observe_instruction(0x106252u);gp[eax]=this->flags.shift(gp[eax],logic::instance_shift,4);
            this->push(0x106255u,gp[edi]);
            return 0x106256u;
        case count:return 0x10625au;
        case kind:return 0x106270u;
        case conditional:return 0x10628bu;
        }
        return 0;
    }
    void loaded(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;
        using enum Access;
        switch(a) {
        case object_table:case object_address:gp[ecx]=v;break;
        case object_datums:case instances:gp[edx]=v;break;
        case object_tag:gp[eax]=v;break;
        case tag:gp[edi]=v;break;
        case count:gp[edx]=v;break;
        case kind:set_low_byte(gp[ecx],v);break;
        case conditional:this->flags.minus(v&0xffffu,0u,2);break;
        }
    }
    void stored(Access,std::uint32_t,std::uint32_t){}
    bool has_slots() {
        observe_instruction(0x106260u);set_low_byte(this->gp[eax],this->flags.logic(0u,1));
        observe_instruction(0x106262u);this->test32(this->gp[edx]);
        observe_instruction(0x106264u);
        const bool positive=!this->flags.zf && this->flags.sf==this->flags.of;
        if(!positive)this->reached(Branch::no_slots);
        return positive;
    }
    void walking() {
        auto &gp=this->gp;
        this->push(0x106266u,gp[esi]);
        observe_instruction(0x106267u);gp[esi]=gp[ecx]+logic::slots;
        observe_instruction(0x10626du); // LEA ECX,[ECX]
        walked=true;
    }
    std::uint32_t slot_address()const{return this->gp[esi];}
    bool active_kind(std::uint32_t value) {
        static constexpr std::uint32_t sites[]{0x106272u,0x106277u,0x10627cu,0x106281u};
        static_assert(std::size(sites)==std::size(logic::active_kinds));
        for(unsigned n=0;n<std::size(sites);++n) {
            observe_instruction(sites[n]);this->flags.minus(value,logic::active_kinds[n],1);
            observe_instruction(sites[n]+3u);
            if(this->flags.zf){this->reached(Branch::active_kind);return true;}
        }
        return false;
    }
    bool conditional_kind(std::uint32_t value) {
        observe_instruction(0x106286u);this->flags.minus(value,logic::conditional_kind,1);
        observe_instruction(0x106289u);
        this->reached(this->flags.zf ? Branch::conditional_kind : Branch::other_kind);
        return this->flags.zf;
    }
    bool has_conditional_flag() {
        observe_instruction(0x106293u);
        return !this->flags.zf;
    }
    void activate() {
        observe_instruction(0x106295u);set_low_byte(this->gp[eax],1u);
    }
    bool next_slot() {
        auto &gp=this->gp;
        observe_instruction(0x106297u);gp[esi]=this->flags.plus(gp[esi],logic::slot_size,4);
        observe_instruction(0x10629au);gp[edx]=this->flags.increment(gp[edx],4,true);
        observe_instruction(0x10629bu);
        return !this->flags.zf;
    }
    void run() {
        auto &gp=this->gp;
        Memory<Kinds> memory{*this};
        logic::slot_kinds::any(memory,*this,gp[eax]);
        if(walked)gp[esi]=this->pop(0x10629du);
        gp[edi]=this->pop(0x10629eu);this->ret(0x10629fu,0);this->publish(0x10629fu);
    }
};
template<bool LiteralCallbacks=true,class State> void run_native(State &s) {
    Kinds<State,true,LiteralCallbacks>{s,nullptr,nullptr}.run();
}
template<class State,class Reference> bool bridge(State &s,Reference reference) {
    if constexpr(requires{s.active_mmx;})if(s.active_mmx)return false;
    std::uint32_t *cursor;
    if(!native_object_tick_detail::admitted(s,0x106230u,0x10629fu,cursor,reference_mode()))return false;
    native_object_tick_detail::execute(s,cursor,verify_mode(),coverage(),summary().calls,summary(),reference,
        [&](State &v,std::uint32_t *c,Trace<State> *t){return Kinds<State>(v,c,t);});
    return true;
}
} // namespace halo2::native_slot_kinds_detail
