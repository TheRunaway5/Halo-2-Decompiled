#pragma once

#include "audio/native_tu15_sound_pcm_bit_reader.hpp"

namespace halo2::native_tu15_sound::pcm_packet_prepare {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::short_input;
using pcm_bits::signed_word;

constexpr std::uint32_t unexpected_end=0x80004005u;

inline void reset_and_refill(Call &c,std::uint32_t reset,std::uint32_t refill) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(reset-1u,ebx);c.push(reset,reset+5u);c.owner(reset,0x396f35u,4u);
    eax=ebp+8u;c.push(refill-2u,eax);c.push(refill-1u,ebx);
    c.push(refill,refill+5u);c.owner(refill,0x396f4eu,8u);
    compare_flags(c.abi,eax,edi);
}

inline void rewind(Call &c,std::uint32_t site) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=esi+0x30u;c.push(site-1u,eax);c.push(site,site+5u);c.owner(site,0x3970dau,4u);
}

inline std::uint32_t seek_unsequenced(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    if(signed_word(u32(c.memory,eax+4u))<0) {
        ecx=u32(c.memory,esi+0x3cu);
        store(c.memory,c.observe,0x3946a7u,eax+4u,ecx);
    }
    eax=u32(c.memory,esi);ecx=u32(c.memory,esi+0x3cu);
    const auto previous=u32(c.memory,eax+4u);
    compare_flags(c.abi,ecx,previous);ecx-=previous;
    if(ecx)rewind(c,0x3946b8u);
    eax=u32(c.memory,esi);ecx=u32(c.memory,esi+0x3cu);
    compare_flags(c.abi,ecx,u32(c.memory,eax+4u));
    if(ecx==u32(c.memory,eax+4u)) {
        ebx=esi+0x30u;
        do {
            reset_and_refill(c,0x3946cbu,0x3946d5u);
            if(signed_word(eax)<0)return eax;
            compare_flags(c.abi,u32(c.memory,esi+0x28u),edi);
            if(u32(c.memory,esi+0x28u))return short_input;
            eax=u32(c.memory,esi);ecx=u32(c.memory,esi+0x3cu);
            compare_flags(c.abi,ecx,u32(c.memory,eax+4u));
        }while(ecx==u32(c.memory,eax+4u));
    }
    eax=u32(c.memory,esi);ecx=u32(c.memory,esi+0x3cu);
    store(c.memory,c.observe,0x3946f6u,eax+4u,ecx);
    compare_flags(c.abi,u32(c.memory,esi+0x28u),edi);
    return u32(c.memory,esi+0x28u)?unexpected_end:0u;
}

inline std::uint32_t seek_sequenced(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    compare_flags(c.abi,u32(c.memory,esi+0x3cu),edi);
    if(!u32(c.memory,esi+0x3cu)) {
        ebx=esi+0x30u;
        do {
            reset_and_refill(c,0x3945f3u,0x3945fdu);
            if(signed_word(eax)<0)return eax;
            compare_flags(c.abi,u32(c.memory,esi+0x28u),edi);
            if(u32(c.memory,esi+0x28u))return short_input;
            compare_flags(c.abi,u32(c.memory,esi+0x3cu),edi);
        }while(!u32(c.memory,esi+0x3cu));
    }
    const auto header=u32(c.memory,esi+0x3cu);
    edx=u32(c.memory,esi);eax=header>>28u;ecx=eax-u32(c.memory,edx+4u);ebx=1u;
    if(ecx!=ebx)ecx+=16u;
    store(c.memory,c.observe,ecx==ebx?0x394638u:0x394633u,esi+4u,unsigned(ecx!=ebx));
    store(c.memory,c.observe,0x39463bu,edx+4u,eax);
    ecx=(header>>24u)&15u;
    store16(c.memory,c.observe,0x39464bu,esi+8u,ecx);
    c.push(0x39464fu,29u);ecx=c.pop()-u32(c.memory,edx+8u);
    eax=pcm_bits::shift_right(header<<8u,ecx);
    compare_flags(c.abi,eax,edi);
    store(c.memory,c.observe,0x39465cu,ebp-4u,eax);
    if(!eax)rewind(c,0x394665u);
    store(c.memory,c.observe,0x39466au,esi+0x3cu,edi);
    return 0u;
}

inline void reset_channel_history(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=0;
    const auto channels=u16(c.memory,ebx+0x58u);
    eax=0;
    while(ecx<channels) {
        edx=u32(c.memory,ebx+0x3a0u);
        low16(esi,u16(c.memory,ebx+0x394u));
        ++ecx;
        store16(c.memory,c.observe,0x394757u,eax*0x70u+edx+0x38u,esi);
        edx=channels;eax=std::uint32_t(std::int32_t(std::int16_t(ecx)));
    }
    edx=u32(c.memory,ebx+0x3b4u);
    if(edx) {
        edi=edx;edx=u32(c.memory,ebp+8u)+u32(c.memory,ebp-8u);
        for(ecx=edx/4u;ecx;--ecx,edi+=4u)store(c.memory,c.observe,0x394782u,edi,0u);
        for(ecx=edx&3u;ecx;--ecx,++edi)store8(c.memory,c.observe,0x394789u,edi,0u);
    }
    store(c.memory,c.observe,0x39478eu,ebx+0x50u,1u);
    store(c.memory,c.observe,0x394791u,ebx+0x4cu,1u);
}

inline std::uint32_t recover_sequence(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ebx=u32(c.memory,esi);ecx=u16(c.memory,ebx+0x58u);
    const auto samples=u32(c.memory,ebx+0x31cu)*ecx;
    c.push(0x394688u,8u);store(c.memory,c.observe,0x39468au,ebp+8u,samples*2u);
    edi=c.pop();edx=std::uint32_t(signed_word(samples)%signed_word(edi));
    eax=std::uint32_t(signed_word(samples)/signed_word(edi));
    c.push(0x394691u,24u);edi=c.pop();
    eax+=ecx*2u;store(c.memory,c.observe,0x394697u,ebp-8u,eax);
    for(;;) {
        const auto to_skip=u32(c.memory,ebp-4u);
        compare_flags(c.abi,to_skip,edi);
        if(signed_word(to_skip)<=signed_word(edi))break;
        c.push(0x394716u,edi);eax=esi+0x30u;c.push(0x39471au,eax);
        c.push(0x39471bu,0x394720u);c.owner(0x39471bu,0x3972adu,8u);
        logic_flags(c.abi,eax,4u);
        if(signed_word(eax)<0)return eax;
        store(c.memory,c.observe,0x394724u,ebp-4u,to_skip-edi);
    }
    c.push(0x39472cu,u32(c.memory,ebp-4u));esi+=0x30u;c.push(0x394732u,esi);
    c.push(0x394733u,0x394738u);c.owner(0x394733u,0x3972adu,8u);
    logic_flags(c.abi,eax,4u);
    if(signed_word(eax)<0)return eax;
    reset_channel_history(c);
    return 0u;
}

// 3945C3 prepares the next coded packet. It uses the original packet
// sequence field to identify discontinuities and reset channel history.
inline void prepare_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3945c3u,ebp);ebp=esp;c.push(0x3945c6u,ecx);c.push(0x3945c7u,ecx);
    c.push(0x3945c8u,ebx);c.push(0x3945c9u,esi);esi=u32(c.memory,ebp+8u);eax=u32(c.memory,esi);
    c.push(0x3945cfu,edi);edi=0;
    store(c.memory,c.observe,0x3945d2u,esi+0x14u,0u);
    store(c.memory,c.observe,0x3945d5u,esi+4u,0u);
    store16(c.memory,c.observe,0x3945d8u,esi+8u,1u);
    const auto has_sequence=u32(c.memory,eax+0x64u);
    compare_flags(c.abi,has_sequence,edi);
    store(c.memory,c.observe,0x3945e1u,ebp-4u,0u);
    eax=has_sequence?seek_sequenced(c):seek_unsequenced(c);
    if(!eax) {
        const auto missed=u32(c.memory,esi+4u);
        compare_flags(c.abi,missed,edi);
        if(missed)eax=recover_sequence(c);
        if(!eax)logic_flags(c.abi,eax,4u);
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_packet_prepare

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_packet_prepare_kernels() {
    static constexpr Kernel entries[]{
        {0x3945c3u,source_eligibility::run<pcm_packet_prepare::prepare_packet>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
