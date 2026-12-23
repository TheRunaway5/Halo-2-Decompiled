#pragma once
// Boundary adapter for the kind entry, entered at 11E060
// (native_tu15_kind_entry_systems.hpp). Its callers keep the original ABI,
// which the adapter owns: ESI the owner, EDX the kind; the entry in EAX;
// ECX the index (shifted and added for a selected entry) and EDX the count
// as the original leaves them; the flags of the last instruction that sets
// them; RET. Each access publishes its original instruction.
// HALO2_REFERENCE_KIND_ENTRY=1 restores the translated body.
// HALO2_VERIFY_KIND_ENTRY=1 records the native run and replays the
// unmodified translated body against it, as in native_tu15_object_tick.hpp.
#include "gameplay/units/native_tu15_observed_effect_owner.hpp"
#include "physics/runtime/native_tu15_kind_entry_systems.hpp"

namespace halo2::native_kind_entry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
namespace logic=halo2::native_kind_entry;
inline bool reference_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_REFERENCE_KIND_ENTRY");return p && *p;}();
    return value;
}
inline bool verify_mode() {
    static const bool value=[]{const auto *p=std::getenv("HALO2_VERIFY_KIND_ENTRY");return p && *p;}();
    return value;
}
enum Branch : unsigned {other_kind, first_index, second_index, selected, first, empty, branch_count};
inline std::atomic<std::uint64_t> &coverage(){static std::atomic<std::uint64_t> value{0};return value;}
struct VerifySummary : native_object_tick_detail::Tally {
    std::atomic<std::uint64_t> calls{};
    ~VerifySummary() {
        if(calls)std::fprintf(stderr,"Kind entry verify: %llu calls; %llu ordered accesses (%llu stores) identical, "
            "coverage %llx\n",(unsigned long long)calls.load(),(unsigned long long)accesses.load(),
            (unsigned long long)stores.load(),(unsigned long long)coverage().load());
    }
};
inline VerifySummary &summary(){static VerifySummary value;return value;}
struct LocalCases {
    std::uint32_t operator()(std::uint32_t target, SourcePhysicsContactImage) const {
        if (target == logic::first_case || target == logic::second_case) return target;
        throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }
};
template<class State,class Canonical> struct KindEntry : Port<State> {
    using Access=logic::kind_entry::Access;
    Canonical &canonical;
    KindEntry(State &s,std::uint32_t *c,Trace<State> *t,Canonical &branch):Port<State>(s,c,t,{}),canonical(branch){}
    std::uint32_t instruction(Access a,std::uint32_t) {
        using enum Access;
        switch(a) {
        case kind_case:return 0x11e069u;
        case count:return 0x11e079u;
        case entries:return 0x11e083u;
        case first_entry:this->test32(this->gp[edx]);return 0x11e095u;
        }
        return 0;
    }
    void loaded(Access a,std::uint32_t,std::uint32_t v) {
        auto &gp=this->gp;
        using enum Access;
        if(a==count){gp[edx]=v;this->flags.minus(gp[ecx],v,4);}                                // MOV EDX; CMP ECX,EDX
        else if(a==first_entry)gp[eax]=v;
    }
    void stored(Access,std::uint32_t,std::uint32_t){}
    // XOR ECX,ECX (entry 0) or MOV ECX,1 (entry 1).
    void selected(std::uint32_t index) {
        if(index==0)this->gp[ecx]=this->flags.logic(0u,4);else this->gp[ecx]=index;
        this->reached(index==0?Branch::first_index:Branch::second_index);
    }
    std::uint32_t case_target(std::uint32_t target) const {
        // These two addresses are identity mapped in the authenticated TU1.5
        // table. Defer any other word to the owning unit's full mapping.
        if (target == logic::first_case || target == logic::second_case) return target;
        return canonical(target,this->s.image);
    }
    [[noreturn]] void unknown_case(){throw std::runtime_error("Required original solver dispatch target unavailable");}
    std::uint32_t evaluate() {
        auto &gp=this->gp;
        // XOR EAX,EAX; XOR ECX,ECX; CMP EDX,3.
        gp[eax]=this->flags.logic(0u,4);gp[ecx]=this->flags.logic(0u,4);this->flags.minus(gp[edx],3u,4);
        if(gp[edx]>=logic::table_kinds)this->reached(Branch::other_kind);
        Memory<KindEntry> memory{*this};
        const auto result=logic::kind_entry::of(memory,*this,gp[esi],gp[edx]);
        using logic::kind_entry::Outcome;
        std::uint32_t exit=0x11e09bu;
        switch(result.outcome) {
        case Outcome::selected:
            // SHL ECX,4; ADD ECX,EAX (the list); MOV EAX,ECX.
            this->reached(Branch::selected);
            (void)this->flags.plus(this->flags.shift(gp[ecx],4u,4),result.entry-logic::entry_size*result.index,4);
            gp[ecx]=result.entry;gp[eax]=result.entry;exit=0x11e090u;break;
        case Outcome::first:this->reached(Branch::first);break;
        case Outcome::empty:this->reached(Branch::empty);this->test32(gp[edx]);break;
        }
        return exit;
    }
    void run() {
        const auto exit=evaluate();
        this->ret(exit,0);this->publish(exit);
    }
};
template<class State,class Reference,class Canonical=LocalCases>
bool bridge(State &s,Reference reference,Canonical canonical={}) {
    return native_observed_effect::run(s,true,0x11e060u,0x11e09bu,reference_mode(),verify_mode(),coverage(),summary(),reference,
        [&](State &v,std::uint32_t *c,Trace<State> *t){return KindEntry<State,Canonical>(v,c,t,canonical);});
}
} // namespace halo2::native_kind_entry_detail
