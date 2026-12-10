#pragma once

#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

inline bool has_empty_clock_source(const SourcePhysicsContactMemory &memory) {
    using physics_step_detail::r;
    const auto pool=r(memory,0x4f2c4cu,4);
    return pool && !r(memory,pool+0x38u,4);
}

// The busy-clock path reads the live clock before examining the source
// array. An empty array returns through 1283D8 without a timed update.
template<class State,class Push,class Store> void drain_empty_sound_clock(State &s,Push push,Store store) {
    using physics_step_detail::r;
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=s.gp;
    auto &flags=s.flags;
    push(0x1282f9u,ebp);
    push(0x1282fau,0x1282ffu);
    eax=r(s.memory,0x41b774u,4);
    s.instruction_literal(0x33b595u);
    eax=r(s.memory,eax,4);
    s.pop();
    ebp=r(s.memory,0x4f2c4cu,4);
    edx=flags.logic(0,4);ecx=ebp;
    store(0x128309u,esp+0xcu,4,eax);
    push(0x12830du,0x128312u);
    auto eflags=s.other_flags|flags.bits();
    native_effect_slot_scan_detail::run(s.memory,s.gp,eflags,s.observe);
    s.other_flags=eflags&~0x8d5u;flags.load(eflags);
    ecx=eax;flags.minus(ecx,ebx,4);eax=ebx;
    flags.minus(eax,ebx,4);
    ebp=s.pop();
}

} // namespace halo2::native_campaign_map_retirement_tu15
