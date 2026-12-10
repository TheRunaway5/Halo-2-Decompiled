#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

// 3825D0 publishes the stock rule instances. Each of their virtual +8
// shutdown slots is the call-free 31D400 owner, including the shared instance
// used by two registered rules. Empty slots return before clearing the index.
template<class State> bool retire_rules(State &s) {
    using physics_step_detail::r;
    auto &g=s.gp;
    constexpr auto game=0x4f63b8u;
    constexpr auto rules=0x56dfa0u;
    const auto descriptor=r(s.memory,game,4);
    if(!descriptor)return false;
    const auto rule=r(s.memory,rules+r(s.memory,descriptor+0xc14u,4)*4u,4);
    const auto table=rule?r(s.memory,rule,4):0u;
    if(rule && r(s.memory,table+8u,4)!=0x31d400u)return false;
    g[0]=descriptor;g[1]=rule;
    if(s.flags.logic(rule,4)) {
        g[2]=table;
        s.instruction_literal(0x15a648u);
        s.push(0x15a648u,0x15a64bu);
        s.pop();
        g[0]=r(s.memory,game,4);
        s.instruction_literal(0x15a650u);
        physics_step_detail::w(s.memory,s.observe,0x15a650u,g[0]+0xc14u,4,0xffffffffu);
    }
    s.pop();
    return true;
}

} // namespace halo2::native_campaign_map_retirement_tu15
