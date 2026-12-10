#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"
#include <array>
#include <bit>
#include <xmmintrin.h>
#include <emmintrin.h>

namespace halo2::native_campaign_map_retirement_tu15 {

// 229470 tail-calls 229790. Reset the shared feedback bank before setting
// the four users' empty effect slots and clearing their motor outputs.
template<class State> void retire_controller_feedback(State &s) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    using Word=std::uint32_t;
    auto &g=s.gp;
    auto &flags=s.flags;
    const auto store=[&](Word pc,Word at,unsigned width,Word value) {
        s.instruction_literal(pc);
        w(s.memory,s.observe,pc,at,width,value);
    };
    const auto push=[&](Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    };
    s.instruction_literal(0x229470u);
    push(0x229790u,g[1]);
    g[2]=r(s.memory,0x50ebf8u,4);
    const auto one=r(s.memory,0x46a0d0u,4);
    s.xmm[0]=_mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(one)));
    push(0x22979fu,g[6]);
    push(0x2297a0u,g[7]);
    g[0]=flags.logic(0,4);
    g[7]=g[2];
    g[1]=0x8bu;
    const auto stride=s.other_flags&0x400u?0xfffffffcu:4u;
    while(g[1]) {
        store(0x2297aau,g[7],4,g[0]);
        g[7]+=stride;
        --g[1];
    }
    g[6]=g[2]+8u;
    g[7]=4u;
    g[2]=flags.logic(0xffffffffu,4);
    do {
        g[0]=g[6];
        g[1]=8u;
        do {
            store(0x2297d0u,g[0]-8u,4,g[2]);
            store(0x2297d3u,g[0]-4u,4,g[2]);
            store(0x2297d6u,g[0],4,one);
            g[0]=flags.plus(g[0],0xcu,4);
            g[1]=flags.increment(g[1],4,true);
        } while(g[1]);
        g[6]=flags.plus(g[6],0x88u,4);
        g[7]=flags.increment(g[7],4,true);
    } while(g[7]);

    const auto selected=[&](Word profile,Word pc) {
        g[1]=flags.right(r(s.memory,profile,4),1u,4,false);
        const auto first_byte=flags.logic(~g[1]&1u,1);
        g[1]=(g[1]&0xffffff00u)|first_byte;
        store(pc,g[4]+3u,1,first_byte);
    };
    g[0]=flags.right(r(s.memory,0x55d770u,4),4u,4,false);
    flags.logic(g[0]&1u,1);
    g[7]=s.pop();
    g[6]=s.pop();
    if(!flags.zf)selected(0x55d884u,0x229804u);
    struct Device {Word flags,profile,first,second,saved_byte;};
    constexpr std::array<Device,3> other_devices{{
        {0x55e3e4u,0x55e4f8u,0x229816u,0x22981cu,0x229831u},
        {0x55f058u,0x55f16cu,0x229841u,0x229847u,0x22985cu},
        {0x55fcccu,0x55fde0u,0x22986cu,0x229872u,0x229887u}}};
    for(unsigned index=0;index<other_devices.size();++index) {
        const auto &device=other_devices[index];
        g[2]=r(s.memory,device.flags,4);
        if(index==0)g[0]=flags.logic(0,4);
        g[2]=flags.right(g[2],4u,4,false);
        flags.logic(g[2]&1u,1);
        const auto at=0x4f2c24u+4u*index;
        store(device.first,at,2,g[0]);
        store(device.second,at+2u,2,g[0]);
        if(!flags.zf)selected(device.profile,device.saved_byte);
    }
    store(0x22988bu,0x4f2c30u,2,g[0]);
    store(0x229891u,0x4f2c32u,2,g[0]);
    g[1]=s.pop();
    s.pop();
}

} // namespace halo2::native_campaign_map_retirement_tu15
