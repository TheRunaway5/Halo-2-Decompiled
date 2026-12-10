#pragma once

#include "audio/native_tu15_sound_pcm_bit_reader.hpp"

namespace halo2::native_tu15_sound::pcm_vlc {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using pcm_bits::signed_word;

inline bool lookup_group(Call &c,unsigned count,unsigned width) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    for(ebx=count;ebx;--ebx) {
        esi+=(edi>>(32u-width))*2u;
        ecx=u16(c.memory,esi);
        if(ecx&0x8000u)return true;
        edi<<=width;esi+=ecx*2u;
    }
    return false;
}

// 39C527 peeks the codec's left-aligned prefix and resolves the source
// VLC tree. The caller consumes the reported number of bits separately.
inline void lookup_symbol(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39c527u,ebp);ebp=esp;c.push(0x39c52au,esi);
    esi=u32(c.memory,ebp+8u);
    eax=ebp+8u;c.push(0x39c531u,eax);eax=u32(c.memory,ebp+0xcu);
    c.push(0x39c535u,23u);c.push(0x39c537u,eax);
    c.push(0x39c538u,0x39c53eu);c.owner(0x39c538u,u32(c.memory,eax+0x134u),12u);
    logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x39c540u,ebp+0xcu,eax);
    if(signed_word(eax)>=0) {
        eax=u32(c.memory,ebp+8u);
        c.push(0x39c54cu,ebx);c.push(0x39c54du,edi);c.push(0x39c54eu,5u);edi=eax;ebx=c.pop();
        if(!lookup_group(c,ebx,2u)) {
            c.push(0x39c572u,3u);ebx=c.pop();
            if(!lookup_group(c,ebx,2u)) {
                c.push(0x39c58fu,6u);ebx=c.pop();
                lookup_group(c,ebx,1u);
            }
        }
        edi=u32(c.memory,ebp+0x10u);
        store(c.memory,c.observe,0x39c5b6u,edi,(ecx>>10u)&31u);
        edx=u32(c.memory,ebp+0x14u);ecx&=0x3ffu;compare_flags(c.abi,ecx,0x3fcu);
        store(c.memory,c.observe,0x39c5c7u,edx,ecx);
        if(ecx>=0x3fcu) {
            ecx=u16(c.memory,esi+(ecx&3u)*2u+2u);
            store(c.memory,c.observe,0x39c5d3u,edx,ecx);
        }
        edx=u32(c.memory,ebp+0x18u);logic_flags(c.abi,edx,4u);
        if(edx) {
            ecx=u32(c.memory,edi);
            Flags flags;flags.load(c.abi.eflags);eax=flags.shift(eax,ecx,4u);
            c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
            store(c.memory,c.observe,0x39c5e0u,edx,eax);
        }
        edi=c.pop();ebx=c.pop();
    }
    eax=u32(c.memory,ebp+0xcu);esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,20u);
}
} // namespace halo2::native_tu15_sound::pcm_vlc

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_vlc_kernels() {
    static constexpr Kernel entries[]{
        {0x39c527u,source_eligibility::run<pcm_vlc::lookup_symbol>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
