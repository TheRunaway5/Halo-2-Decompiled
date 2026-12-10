#pragma once

#include "audio/native_tu15_sound_pcm_bit_reader.hpp"

namespace halo2::native_tu15_sound::pcm_subframe {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::signed_word;

constexpr std::uint32_t skip_packet=0x80040002u;

// 394BCF advances the sequence of subframe sizes and offsets. A zero
// current size completes the codec frame's window without another slot.
inline void advance_windows(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x394bcfu,esi);esi=u32(c.memory,esp+0xcu);logic_flags(c.abi,esi,4u);
    c.push(0x394bd6u,edi);edi=u32(c.memory,esp+0xcu);eax=u32(c.memory,edi);
    std::uint32_t result=0;
    if(!esi)store(c.memory,c.observe,0x394bdfu,edi+0x2cu,1u);
    else {
        edx=1u;ecx=u32(c.memory,esp+0x14u);
        if(ecx) {
            store(c.memory,c.observe,0x394bf6u,eax+0xa4u,edx);
            store(c.memory,c.observe,0x394bfcu,eax+0xa8u,ecx);
        }
        ecx=u32(c.memory,esp+0x18u);
        if(ecx) {
            store(c.memory,c.observe,0x394c0au,eax+0x1b8u,0u);
            store(c.memory,c.observe,0x394c11u,eax+0x178u,ecx);
            store(c.memory,c.observe,0x394c17u,eax+0x174u,edx);
        }
        ecx=u32(c.memory,eax+0x70u);
        c.push(0x394c20u,ebx);
        const auto size=u32(c.memory,eax+ecx*4u+0x178u);
        const auto boundary=u32(c.memory,eax+ecx*4u+0x1b8u)+size;
        const auto limit=u32(c.memory,eax+0x31cu);
        compare_flags(c.abi,boundary,limit);
        ebx=c.pop();
        if(signed_word(boundary)>=signed_word(limit)) {
            store(c.memory,c.observe,0x394c38u,edi+0x2cu,edx);
            store(c.memory,c.observe,0x394c3bu,eax+0x288u,0u);
            store(c.memory,c.observe,0x394c42u,eax+0x248u,esi);
            store(c.memory,c.observe,0x394c48u,eax+0x244u,edx);
        } else {
            edi=size;edx=boundary;
            store(c.memory,c.observe,0x394c60u,eax+ecx*4u+0x1bcu,edx);
            edx+=esi;store(c.memory,c.observe,0x394c69u,eax+ecx*4u+0x17cu,esi);
            compare_flags(c.abi,edx,limit);
            if(signed_word(edx)>signed_word(limit))result=skip_packet;
            else store(c.memory,c.observe,0x394c7fu,eax+0x174u,u32(c.memory,eax+0x174u)+1u);
        }
    }
    eax=result;if(!eax)logic_flags(c.abi,eax,4u);
    edi=c.pop();esi=c.pop();pop_return(c.memory,c.abi,16u);
}

// 396149 selects the stored coefficient width and its low-bit mask.
inline void coefficient_width(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x396149u,ebp);ebp=esp;
    const auto gain=signed_word(u32(c.memory,ebp+0xcu));
    eax=u32(c.memory,ebp+8u);
    constexpr std::array limits{15,32,40,45};
    constexpr std::array sites{0x396157u,0x39616du,0x39617eu,0x39618fu,0x39619eu};
    std::size_t choice=0;
    while(choice<limits.size() && gain>=limits[choice])++choice;
    ecx=13u-std::uint32_t(choice);
    store(c.memory,c.observe,sites[choice],eax+0x3cu,ecx);
    Flags flags;flags.logic(0u,4u);flags.shift(1u,ecx,4u);
    edx=flags.increment(1u<<ecx,4u,true);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    store(c.memory,c.observe,0x3961aeu,eax+0x40u,edx);
    ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

// 39971F changes only the channel's borrowed entropy table pointers.
inline void select_channel_tables(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39971fu,ebp);ebp=esp;
    eax=u32(c.memory,u32(c.memory,ebp+8u));ecx=u32(c.memory,eax+0x33cu);
    if(ecx>=1u && ecx<=3u) {
        struct Tables {std::uint32_t site,code,run,level;};
        constexpr std::array<std::array<Tables,2>,3> choices{{
            {{{0x399796u,0x3a0050u,0x3a8d58u,0x3a9288u},{0x39977fu,0x3a0a08u,0x3a97b8u,0x3a9c10u}}},
            {{{0x3997d5u,0x39d3c8u,0x3a67b8u,0x3a7228u},{0x3997beu,0x39f0a8u,0x3a7c98u,0x3a84f8u}}},
            {{{0x399758u,0x39ccf8u,0x3a5978u,0x3a5d30u},{0x39973eu,0x39ea08u,0x3a60e8u,0x3a6450u}}},
        }};
        const auto mode=u32(c.memory,eax+0x338u);compare_flags(c.abi,mode,1u);
        eax=u32(c.memory,ebp+0xcu);
        const auto &table=choices[ecx-1u][unsigned(mode==1u)];
        store(c.memory,c.observe,table.site,eax+0x14u,table.code);
        store(c.memory,c.observe,table.site+7u,eax+0x18u,table.run);
        store(c.memory,c.observe,table.site+14u,eax+0x1cu,table.level);
    } else compare_flags(c.abi,ecx,2u);
    ebp=c.pop();pop_return(c.memory,c.abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_subframe
