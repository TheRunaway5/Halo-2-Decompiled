#pragma once

#include "campaign/native_campaign_first_person_reset_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

// 1410F0 visits the four first-person view records via 168C90. The saved
// weapon slots are reset only when the view still names an attached unit.
template<class State,class Retire> class ViewRetirement {
    using Word=std::uint32_t;
    static constexpr Word none=0xffffffffu;
    static constexpr Word view_records=0x4f6498u;
    State &s;
    Retire &retire;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,4,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    void ret(unsigned cleanup=0) {
        s.pop();
        g[4]+=cleanup;
    }

    // 16B1BC sets the low flag in one of the view's two weapon slots.
    void retire_slot_flag() {
        g[0]=flags.product(g[0],0x20ccu);
        g[1]=flags.product(g[1],0x1010u);
        g[0]=flags.plus(g[0],read(view_records),4);
        push(0x16b1ceu,g[6]);
        g[6]=g[1]+g[0]+0xcu;
        g[0]=read(g[6]);
        g[1]=flags.logic(g[0]&1u,4);
        const auto enabled=read(g[4]+8u,1);
        flags.minus(enabled,g[1]&255u,1);
        if(enabled!=g[1]) {
            flags.minus(enabled,0,1);
            g[0]=flags.logic(enabled?g[0]|1u:g[0]&~1u,4);
            store(0x16b1efu,g[6],g[0]);
        }
        g[6]=s.pop();
        ret(4u);
    }

    // 16B16A publishes the detached view before notifying the weapon owners.
    void detach_view() {
        g[2]=flags.product(read(g[4]+4u),0x20ccu);
        g[2]=flags.plus(g[2],read(view_records),4);
        push(0x16b17au,g[6]);
        g[6]=g[0];
        const auto unit=read(g[2]+4u);
        flags.minus(unit,g[6],4);
        if(unit!=g[6]) {
            push(0x16b182u,g[7]);
            g[7]=flags.logic(0,4);
            do {
                g[0]=read(g[4]+0xcu);
                push(0x16b189u,0);
                g[1]=g[7];
                push(0x16b18du,0x16b192u);
                retire_slot_flag();
                g[7]=flags.increment(g[7],4,false);
                flags.minus(g[7],2u,4);
            } while(flags.sf!=flags.of);
            g[0]=read(g[4]+0x10u);
            store(0x16b19cu,g[2],flags.logic(read(g[2])&~1u,4));
            store(0x16b19fu,g[2]+4u,g[6]);
            store(0x16b1a2u,g[2]+8u,g[0]);
            g[6]=flags.logic(0,4);
            g[7]=s.pop();
            do {
                push(0x16b1a8u,g[6]);
                push(0x16b1a9u,read(g[4]+0xcu));
                push(0x16b1adu,0x16b1b2u);
                if(!native_campaign_first_person_reset_tu15::reset_detached_slot(s))
                    retire(s,0x16ad45u,0x16b1adu);
                g[6]=flags.increment(g[6],4,false);
                flags.minus(g[6],2u,4);
            } while(flags.sf!=flags.of);
        }
        g[6]=s.pop();
        ret(8u);
    }

public:
    ViewRetirement(State &state,Retire &callback):s(state),retire(callback),g(s.gp),flags(s.flags) {}
    void run() {
        s.instruction_literal(0x1410f0u);
        push(0x168c90u,g[6]);
        g[6]=flags.logic(0,4);
        do {
            push(0x168c93u,g[6]);
            push(0x168c94u,0x168c99u);
            g[0]=flags.logic(none,4);
            push(0x16b15du,g[0]);
            push(0x16b15eu,read(g[4]+8u));
            push(0x16b162u,0x16b167u);
            detach_view();
            ret(4u);
            g[6]=flags.increment(g[6],4,false);
            flags.minus(g[6],4u,4);
        } while(flags.sf!=flags.of);
        g[6]=s.pop();
        ret();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15
