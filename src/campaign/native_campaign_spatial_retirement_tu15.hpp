#pragma once

#include "campaign/native_campaign_flock_retirement_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"
#include <bit>

namespace halo2::native_campaign_map_retirement_tu15 {

// 2976E0 clears the three retained group links of unlinked type-12
// objects, then disables their pool. Use BCEE0's shared native scan.
template<class State>
void retire_group_links(State &s) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g=s.gp;
    constexpr auto none=0xffffffffu;
    const auto store=[&](auto pc,auto address,auto width,auto value) {
        s.instruction_literal(pc);
        w(s.memory,s.observe,pc,address,width,value);
    };
    const auto push=[&](auto pc,auto value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    };
    const auto next=[&](auto pc,auto continuation) {
        push(pc,continuation);
        native_object_scan_detail::run_source_abi(s);
        s.flags.minus(g[0],g[3],4);
        return g[0];
    };

    g[4]=s.flags.minus(g[4],0x10u,4);
    push(0x2976e3u,g[3]);
    push(0x2976e4u,g[6]);
    const auto iterator=g[0]=g[4]+8u;
    g[3]=s.flags.logic(0,4);
    g[6]=s.flags.logic(none,4);
    push(0x2976eeu,iterator);
    store(0x2976efu,iterator+12u,4,0x86868686u);
    store(0x2976f7u,iterator,4,0x1000u);
    store(0x2976ffu,iterator+4u,1,0u);
    store(0x297703u,iterator+6u,2,0u);
    store(0x297708u,iterator+8u,4,none);
    if(next(0x29770cu,0x297711u)) {
        do {
            const auto attachment=r(s.memory,g[0]+0x134u,4);
            s.flags.minus(attachment,g[3],4);
            if(!attachment) {
                const auto offset=std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory,g[0]+0x13au,2)));
                g[1]=s.flags.plus(g[0],std::uint32_t(std::int32_t(offset)),4);
                s.flags.minus(g[1],g[3],4);
                if(g[1]) {
                    store(0x29772au,g[1]+8u,4,none);
                    store(0x29772du,g[1]+4u,4,none);
                    store(0x297730u,g[1]+12u,4,none);
                }
            }
            g[1]=g[4]+8u;
            push(0x297737u,g[1]);
        } while(next(0x297738u,0x29773du));
        g[2]=r(s.memory,0x510fa8u,4);
        g[6]=s.pop();
        store(0x297748u,g[2]+0x29u,1,0u);
    } else {
        g[0]=r(s.memory,0x510fa8u,4);
        g[6]=s.pop();
        store(0x297756u,g[0]+0x29u,1,0u);
    }
    g[3]=s.pop();
    g[4]=s.flags.plus(g[4],0x10u,4);
    s.pop();
}

// 1CFDD0. The published flag guards the pool drains. Keep the descriptor
// active until the two drains return, then reacquire it for the final store.
template<class State,class Retire>
void retire_spatial_pools(State &s,Retire &retire) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g=s.gp;
    constexpr auto descriptor=0x5020a8u;
    const auto store=[&](auto pc,auto address) {
        s.instruction_literal(pc);
        w(s.memory,s.observe,pc,address,1,0);
    };
    s.instruction_literal(0x1cfdd0u);
    g[0]=r(s.memory,descriptor,4);
    const auto active=r(s.memory,g[0]+1u,1);
    g[1]=(g[1]&0xffffff00u)|active;
    s.instruction_literal(0x1cfdd8u);
    s.push(0x1cfdd8u,g[3]);
    g[3]&=0xffffff00u;
    s.flags.minus(active,0,1);
    if(active) {
        g[1]=r(s.memory,0x52be7cu,4);
        g[2]=r(s.memory,0x52be80u,4);
        g[0]=r(s.memory,0x50eef8u,4);
        store(0x1cfdf0u,g[1]+0x29u);
        g[1]=r(s.memory,0x50eefcu,4);
        store(0x1cfdf9u,g[2]+0x29u);
        g[2]=r(s.memory,0x50eee0u,4);
        store(0x1cfe02u,g[0]+0x29u);
        g[0]=r(s.memory,0x50eedcu,4);
        store(0x1cfe0au,g[1]+0x29u);
        g[1]=r(s.memory,0x52d87cu,4);
        store(0x1cfe13u,g[2]+0x29u);
        g[2]=r(s.memory,0x50eef4u,4);
        store(0x1cfe1cu,g[0]+0x29u);
        g[0]=r(s.memory,0x50eef0u,4);
        store(0x1cfe24u,g[1]+0x29u);
        g[1]=r(s.memory,0x50eeecu,4);
        store(0x1cfe2du,g[2]+0x29u);
        g[2]=r(s.memory,0x5020c8u,4);
        store(0x1cfe36u,g[0]+0x29u);
        store(0x1cfe39u,g[1]+0x29u);
        store(0x1cfe3cu,g[2]+0x29u);
        s.instruction_literal(0x1cfe3fu);
        s.push(0x1cfe3fu,0x1cfe44u);
        retire_group_links(s);
        g[0]=r(s.memory,0x505e70u,4);
        store(0x1cfe49u,g[0]+0x29u);
        s.instruction_literal(0x1cfe4cu);
        s.push(0x1cfe4cu,0x1cfe51u);
        retire_flock_members(s,retire);
        g[1]=r(s.memory,descriptor,4);
        store(0x1cfe57u,g[1]+1u);
    }
    g[3]=s.pop();
    s.pop();
}

} // namespace halo2::native_campaign_map_retirement_tu15
