#pragma once

#include "campaign/native_campaign_map_clock_retirement_tu15.hpp"
#include "campaign/native_campaign_map_dsp_effect_tu15.hpp"
#include "campaign/native_campaign_map_timed_audio_retirement_tu15.hpp"
#include "campaign/native_campaign_source_audio_reset_tu15.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

// 1282C0 drains the audio clock before source shutdown when the three
// driver flags request it. Active fades keep their separate provider.
template<class State,class Retire>
bool retire_source_audio(State &s,Retire &retire) {
    constexpr auto sound_state=0x4f2c50u;
    auto &g=s.gp;
    auto &flags=s.flags;
    const auto read=[&](auto address,unsigned width=4) {
        return physics_step_detail::r(s.memory,address,width);
    };
    const auto load_flag=[&](auto value) {
        g[1]=(g[1]&0xffffff00u)|value;
        return flags.logic(value,1)!=0;
    };
    const auto push=[&](auto site,auto value) {
        s.instruction_literal(site);
        s.push(site,value);
    };
    const auto write=[&](auto site,auto address,unsigned width,auto value) {
        s.instruction_literal(site);
        physics_step_detail::w(s.memory,s.observe,site,address,width,value);
    };
    const auto call=[&](auto site,auto address,auto return_address) {
        push(site,return_address);
        if(address==0x16e600u && matches_map_sound_pool(s.memory,g[6],site==0x1283f3u))reset_map_sound_pool(s);
        else if(address!=0x3856edu || !MapDspEffect(s).write())retire(s,address,site);
    };

    const auto sound=read(sound_state);
    if(!sound)return false;
    const auto paused=read(sound+0x7bu,1);
    const bool drain_clock=!paused && read(sound+0x78u,1) && read(sound+0x79u,1) && read(sound+0x7au,1);
    const bool empty_clock_sources=drain_clock && has_empty_clock_source(s.memory);
    if(drain_clock && !empty_clock_sources && !supports_timed_map_sound_clock(s.memory))return false;

    s.instruction_literal(0x1282c0u);
    g[0]=sound;
    g[4]=flags.minus(g[4],8u,4);
    push(0x1282cbu,g[3]);
    g[3]=flags.logic(0xffffffffu,4);
    const auto clock_paused=load_flag(paused);
    push(0x1282d1u,g[6]);
    if(!clock_paused && load_flag(read(sound+0x78u,1)) && load_flag(read(sound+0x79u,1)))
        load_flag(read(sound+0x7au,1));

    if(empty_clock_sources)drain_empty_sound_clock(s,push,write);
    else if(drain_clock)MapTimedSoundClock(s).run();
    push(0x1283d9u,0u);
    push(0x1283dbu,0x1283e0u);
    if(!reset_inactive_source_audio(s,push,write))retire(s,0x128fd0u,0x1283dbu);
    g[6]=read(0x50ebe8u);
    flags.logic(g[6],4);
    g[0]=read(sound_state);
    write(0x1283edu,g[0]+0x7au,1,0u);
    if(g[6])call(0x1283f3u,0x16e600u,0x1283f8u);
    g[6]=read(0x52d668u);
    if(flags.logic(g[6],4))call(0x128402u,0x16e600u,0x128407u);
    write(0x128407u,0x52d664u,4,0u);
    push(0x128411u,0x128416u);
    reset_source_dsp(s,push,write,call);
    g[0]=flags.plus(read(0x52d674u),0x2a98u,4);
    write(0x128420u,g[0],4,g[3]);
    g[6]=s.pop();
    write(0x128423u,g[0]+4u,4,g[3]);
    g[3]=s.pop();
    g[4]=flags.plus(g[4],8u,4);
    s.pop();
    return true;
}

} // namespace halo2::native_campaign_map_retirement_tu15
