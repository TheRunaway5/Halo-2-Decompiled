#pragma once

#include "campaign/native_campaign_map_active_audio_retirement_tu15.hpp"
#include "campaign/native_campaign_map_sound_pool_reset_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

// 128FD0 with the shutdown caller's zero mask. Drain the active manager
// with admitted source and controller associations and an empty driver voice
// table. Read the original clock before draining loops and pools.
template<class State,class Push,class Store>
bool reset_inactive_source_audio(State &s,Push push,Store store) {
    auto &g=s.gp;
    auto &flags=s.flags;
    const auto read=[&](auto address,unsigned width=4) {
        return physics_step_detail::r(s.memory,address,width);
    };
    const auto sound=read(0x4f2c50u);
    const auto loops=read(0x50ebe8u);
    const auto active=read(sound+0x78u,1);
    if((loops && !matches_map_sound_pool(s.memory,loops,true)) ||
       (active && !MapActiveAudioRetirement(s).admitted()))return false;

    push(0x128fd0u,g[1]);
    g[0]=0;
    push(0x128fd5u,g[3]);
    g[3]=0;
    flags.logic(0,1);
    store(0x128fe5u,g[4]+7u,1,0u);
    g[0]=sound;
    store(0x128feeu,g[4]+0xcu,1,0u);
    g[1]=(g[1]&0xffffff00u)|read(sound+0x7bu,1);
    if(flags.logic(g[1]&0xffu,1)) {
        store(0x128ffbu,sound+0x7du,1,1u);
        store(0x128fffu,sound+0x7bu,1,0u);
        store(0x129003u,sound+0x7du,1,0u);
    }
    g[1]=(g[1]&0xffffff00u)|active;
    if(flags.logic(active,1))MapActiveAudioRetirement(s).run();
    push(0x12912eu,0x129133u);
    g[0]=read(0x41b774u);
    s.instruction_literal(0x33b595u);
    g[0]=read(g[0]);
    s.pop();

    g[1]=read(0x4f2c50u);
    store(0x129139u,g[1]+0x80u,4,g[0]);
    g[0]=flags.logic(0xffffffffu,4);
    g[2]=flags.logic(0,4);
    store(0x129144u,g[1]+0x1f8u,4,g[0]);
    store(0x12914au,g[1]+0x200u,4,g[0]);
    g[0]=read(0x4f9b58u);
    store(0x129155u,g[1]+0x84u,4,0u);
    flags.logic(0,1);
    store(0x12915du,g[0]+0x20u,4,0u);
    store(0x129160u,g[0]+0x24u,4,0u);
    g[3]=s.pop();

    push(0x129166u,0x12916bu);
    SourceLoopPoolRetirement(s).run();
    g[1]=s.pop();
    s.pop();
    g[4]+=4u;
    return true;
}

// 197230 writes the four reset packets through the DSP interface. The
// callback sees the original six stack arguments and register owner each time.
template<class State,class Push,class Store,class Call>
void reset_source_dsp(State &s,Push push,Store store,Call call) {
    auto &g=s.gp;
    auto &flags=s.flags;
    const auto read=[&](auto address) {
        return physics_step_detail::r(s.memory,address,4);
    };
    constexpr auto controls=0x51df90u;
    g[1]=read(controls);
    g[0]=read(0x52d674u);
    push(0x19723bu,g[6]);
    g[6]=read(g[0]+0x2ab0u);
    const auto packet=[&](auto site,auto index,auto reg,auto offset) {
        push(site,0u);
        push(site+2u,8u);
        g[reg]=flags.plus(g[reg],offset,4);
        push(site+7u,g[reg]);
        push(site+8u,0x20u);
        push(site+10u,index);
        push(site+12u,g[6]);
        call(site+13u,0x3856edu,site+18u);
    };
    packet(0x197242u,4u,1u,0x28u);
    g[2]=read(controls);
    packet(0x19725au,5u,2u,0x30u);
    g[0]=read(controls);
    packet(0x197271u,6u,0u,0x38u);
    g[1]=read(controls);
    packet(0x197289u,7u,1u,0x40u);
    g[0]=read(controls);
    flags.logic(g[0],4);
    g[6]=s.pop();
    if(g[0]) {
        store(0x1972a5u,g[0]+0x24u,2,0u);
        store(0x1972abu,g[0]+0x22u,2,0u);
    }
    s.pop();
}

} // namespace halo2::native_campaign_map_retirement_tu15
