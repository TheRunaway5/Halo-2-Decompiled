#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_tu15_memory_pool_release {

// 191220 takes a slot containing the payload address and returns its block
// to the supply count. Relink both neighbors, or publish the new endpoints.
template<class State> void release_slot(State &s) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g=s.gp;
    const auto store=[&](std::uint32_t pc,std::uint32_t address,std::uint32_t value) {
        s.instruction_literal(pc);
        w(s.memory,s.observe,pc,address,4,value);
    };
    s.instruction_literal(0x191220u);
    g[0]=r(s.memory,g[0],4);
    g[1]=r(s.memory,g[0]-0x10u,4);
    g[0]=s.flags.minus(g[0],0x10u,4);
    s.instruction_literal(0x191228u);
    s.push(0x191228u,g[6]);
    store(0x191229u,g[2]+0x30u,s.flags.plus(r(s.memory,g[2]+0x30u,4),g[1],4));
    g[1]=r(s.memory,g[0]+0xcu,4);
    if(s.flags.logic(g[1],4)) {
        g[6]=r(s.memory,g[0]+8u,4);
        store(0x191236u,g[1]+8u,g[6]);
    } else {
        g[1]=r(s.memory,g[0]+8u,4);
        store(0x19123eu,g[2]+0x34u,g[1]);
    }
    g[1]=r(s.memory,g[0]+8u,4);
    s.flags.logic(g[1],4);
    g[6]=s.pop();
    if(g[1]) {
        g[2]=r(s.memory,g[0]+0xcu,4);
        store(0x19124cu,g[1]+0xcu,g[2]);
    } else {
        g[0]=r(s.memory,g[0]+0xcu,4);
        store(0x191253u,g[2]+0x38u,g[0]);
    }
    s.pop();
}

// 1A39B4 releases a payload owned by the common presentation pool.
template<class State> void release_presentation_block(State &s) {
    auto &g=s.gp;
    s.instruction_literal(0x1a39b4u);
    g[2]=physics_step_detail::r(s.memory,0x52be2cu,4);
    g[0]=g[4]+4u;
    s.instruction_literal(0x1a39beu);
    s.push(0x1a39beu,0x1a39c3u);
    release_slot(s);
    s.pop();
    g[4]+=4u;
}

} // namespace halo2::native_tu15_memory_pool_release
