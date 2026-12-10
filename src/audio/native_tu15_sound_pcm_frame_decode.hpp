#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_frame_decode {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::signed_word;

constexpr std::uint32_t packet_finished=4u,skip_packet=0x80040002u;

inline bool prime_frame_input(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebp-0xcu;c.push(0x3947c4u,eax);
    eax=ebx+0x30u;c.push(0x3947c8u,eax);
    c.push(0x3947c9u,0x3947ceu);c.owner(0x3947c9u,0x396f4eu,8u);
    compare_flags(c.abi,eax,edi);
    store(c.memory,c.observe,0x3947d0u,ebp+8u,eax);
    return signed_word(eax)>=0;
}

inline bool start_frame(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,ebx);
    store(c.memory,c.observe,0x394805u,eax+0x3e8u,u32(c.memory,eax+0x3e8u)+1u);
    eax=u32(c.memory,ebx);
    store(c.memory,c.observe,0x39480du,eax+0x70u,0u);
    const auto blocks=u16(c.memory,ebx+8u);
    compare_flags(c.abi,blocks,0u,2u);
    store(c.memory,c.observe,0x394814u,ebx+0x2cu,0u);
    store(c.memory,c.observe,0x394817u,ebx+0x14u,2u);
    if(blocks)return true;
    store(c.memory,c.observe,0x394820u,ebp+8u,packet_finished);
    return false;
}

inline bool prepare_channels(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto continuing=u32(c.memory,ebx+0x2cu);
    compare_flags(c.abi,continuing,0u);
    if(continuing) {
        store(c.memory,c.observe,0x3948a5u,ebx+0x14u,5u);
        return true;
    }
    auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,0u,2u);
    store(c.memory,c.observe,0x39483au,ebp+8u,0u);
    while(edi<channels) {
        edi*=0x70u;
        eax=u32(c.memory,esi+0x3a0u)+edi;
        ecx=s16(c.memory,eax+0x38u);
        const auto slot=u32(c.memory,esi+0x394u);
        compare_flags(c.abi,ecx,slot);
        if(ecx!=slot) {
            const auto floor=u32(c.memory,esi+0x398u);
            compare_flags(c.abi,ecx,floor);
            if(signed_word(ecx)<signed_word(floor)) {
                store(c.memory,c.observe,0x39489cu,ebp+8u,skip_packet);
                return false;
            }
        }
        c.push(0x39485eu,0u);c.push(0x394860u,eax);c.push(0x394861u,esi);
        c.push(0x394862u,0x394867u);c.owner(0x394862u,0x3974a3u,12u);
        eax=u32(c.memory,esi+0x3a0u);
        store(c.memory,c.observe,0x39486du,ebp+8u,u32(c.memory,ebp+8u)+1u);
        store16(c.memory,c.observe,0x394870u,eax+edi+0x38u,0x7fffu);
        edi=s16(c.memory,ebp+8u);channels=u16(c.memory,esi+0x58u);eax=channels;
        compare_flags(c.abi,edi,eax);
    }
    if(channels)logic_flags(c.abi,0u,4u);
    edi=0;
    store(c.memory,c.observe,0x394885u,ebx+0x14u,3u);
    store(c.memory,c.observe,0x39488cu,ebx+0x18u,0u);
    store(c.memory,c.observe,0x39488fu,ebx+0x1cu,0u);
    store16(c.memory,c.observe,0x394892u,ebx+0x24u,0u);
    store16(c.memory,c.observe,0x394896u,ebx+0x26u,0u);
    return true;
}

inline bool unpack_frame(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebp-4u;
    c.push(0x3948afu,eax);c.push(0x3948b0u,ebx);
    c.push(0x3948b1u,0x3948b7u);c.owner(0x3948b1u,u32(c.memory,ebx+0x198u),8u);
    compare_flags(c.abi,eax,edi);
    store(c.memory,c.observe,0x3948b9u,ebp+8u,eax);
    if(signed_word(eax)<0)return false;
    const auto stage=u32(c.memory,ebx+0x18u);
    compare_flags(c.abi,stage,2u);
    if(stage==2u)store(c.memory,c.observe,0x3948c8u,ebx+0x14u,4u);
    return true;
}

inline void publish_frame(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3948cfu,u32(c.memory,ebp+0xcu));c.push(0x3948d2u,esi);
    c.push(0x3948d3u,0x3948d8u);c.owner(0x3948d3u,0x396853u,8u);
    eax=u32(c.memory,ebx);
    store(c.memory,c.observe,0x3948dau,eax+0x70u,u32(c.memory,eax+0x70u)+1u);
}

inline void advance_frame(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto finished=u32(c.memory,ebx+0x2cu);
    compare_flags(c.abi,finished,0u);
    if(!finished) {
        store(c.memory,c.observe,0x394929u,ebx+0x14u,2u);
        return;
    }
    constexpr unsigned window_words=0x34u;
    const auto sequence_mode=u32(c.memory,esi+0x64u);
    compare_flags(c.abi,sequence_mode,0u);
    if(sequence_mode) {
        eax=esi+0x174u;edi=esi+0xa4u;
        c.push(0x3948f3u,window_words);ecx=c.pop();esi=eax;
        for(;ecx;--ecx,edi+=4u,esi+=4u)store(c.memory,c.observe,0x3948f8u,edi,u32(c.memory,esi));
        esi=u32(c.memory,ebp-8u);c.push(0x3948fdu,window_words);esi+=0x244u;ecx=c.pop();edi=eax;
        for(;ecx;--ecx,edi+=4u,esi+=4u)store(c.memory,c.observe,0x394908u,edi,u32(c.memory,esi));
        edi=0;
    }
    const auto blocks=(u16(c.memory,ebx+8u)-1u)&0xffffu;
    store16(c.memory,c.observe,0x39490cu,ebx+8u,blocks);
    low16(eax,blocks);compare_flags(c.abi,blocks,0u,2u);
    store(c.memory,c.observe,0x394917u,ebx+0x14u,1u);
    if(std::int16_t(blocks)<=0)store(c.memory,c.observe,0x394820u,ebp+8u,packet_finished);
}

// 39479D advances the original codec's frame phases around refill, the
// configured coefficient decoder and the channel output cursors.
inline void decode_frame(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39479du,ebp);ebp=esp;esp-=12u;
    eax=u32(c.memory,ebp+0xcu);c.push(0x3947a6u,ebx);ebx=u32(c.memory,ebp+8u);
    c.push(0x3947aau,esi);esi=u32(c.memory,ebx);
    c.push(0x3947adu,edi);edi=0;
    store16(c.memory,c.observe,0x3947b0u,eax,0u);
    const auto needs_input=u32(c.memory,ebx+0x28u);
    compare_flags(c.abi,needs_input,0u);
    store(c.memory,c.observe,0x3947b6u,ebp-8u,esi);
    store(c.memory,c.observe,0x3947b9u,ebp+8u,0u);
    store(c.memory,c.observe,0x3947bcu,ebp-4u,0u);
    if(!needs_input || prime_frame_input(c)) {
        const auto stage=u32(c.memory,ebx+0x14u);
        if(stage>5u)throw FormatError("WMA frame decoder phase exceeds the original state machine");
        eax=0;logic_flags(c.abi,eax,4u);
        bool proceed=true;
        if(!stage) {
            ecx=u32(c.memory,ebx);
            store(c.memory,c.observe,0x3947fdu,ecx+0x78u,1u);
            store(c.memory,c.observe,0x394800u,ebx+0x14u,1u);
        }
        if(stage<=1u)proceed=start_frame(c);
        if(proceed && stage<=2u)proceed=prepare_channels(c);
        if(proceed && stage<=3u)proceed=unpack_frame(c);
        if(proceed) {
            if(stage<=4u)publish_frame(c);
            advance_frame(c);
        }
    }
    eax=u32(c.memory,ebp+8u);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_frame_decode

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_frame_decode_kernels() {
    static constexpr Kernel entries[]{
        {0x39479du,source_eligibility::run<pcm_frame_decode::decode_frame>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
