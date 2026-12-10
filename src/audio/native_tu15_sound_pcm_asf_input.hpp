#pragma once

#include "audio/native_tu15_sound_pcm_asf_packets.hpp"

namespace halo2::native_tu15_sound::pcm_asf_input {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;
using pcm_asf_packets::ReadSites;

constexpr std::uint32_t cache_window=128u,unavailable=18u,read_failed=3u;
enum class Input {available,unavailable,rejected};

inline bool read_packed_prefix(Call &c,bool first) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebp-4u;edi=1u;esi=ebx+0xccu;
    logic_flags(c.abi,edi,4u);
    const ReadSites initial{0x392a3cu,0x392a40u,0x392a47u,0x392a49u,0x392a4fu,0x392a50u};
    const ReadSites following{0x392999u,0x39299du,0x3929a4u,0x3929a6u,0x3929acu,0x3929adu};
    if(!pcm_asf_packets::packet_read(c,ebx,eax,u32(c.memory,esi),1u,first?initial:following))
        return false;
    const auto block=u32(c.memory,ebx+0x34u);
    const auto cursor=u32(c.memory,esi);
    store(c.memory,c.observe,first?0x392a58u:0x3929b5u,esi,cursor+1u);
    store(c.memory,c.observe,first?0x392a5au:0x3929b7u,ebx+0xd8u,block);
    eax=u32(c.memory,ebp-4u);
    store(c.memory,c.observe,first?0x392a63u:0x3929c0u,ebx+0xd4u,1u);
    const auto size=u8(c.memory,eax);
    low8(eax,size);
    store8(c.memory,c.observe,first?0x392a6bu:0x3929c8u,ebx+0x142u,size);
    low16(eax,size);
    ecx=ebx+0x144u;
    store16(c.memory,c.observe,first?0x392a7eu:0x3929dbu,ecx,size);
    if(size)store16(c.memory,c.observe,first?0x392a8au:0x3929e7u,ecx,size-block);
    if(first) {
        const auto limit=u16(c.memory,ebx+0x13eu);
        low16(ecx,limit);
        compare_flags(c.abi,limit,size,2u);
        if(limit>=size)store16(c.memory,c.observe,0x392aaau,ebx+0x13cu,size+unsigned(limit>size));
    } else store16(c.memory,c.observe,0x3929f3u,ebx+0x13cu,u16(c.memory,ebx+0x13cu)+size+1u);
    store8(c.memory,c.observe,0x3929fau,ebx+0x140u,2u);
    return true;
}

inline Input packed_input(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    for(;;) {
        const auto stage=u8(c.memory,ebx+0x140u);
        eax=0;
        switch(stage) {
        case 1:
            if(!read_packed_prefix(c,true))return Input::rejected;
            break;
        case 2: {
            ecx=0;
            if(u32(c.memory,ebx+0xd8u))return Input::available;
            const auto pending=u16(c.memory,ebx+0x144u);
            if(!pending) {
                store8(c.memory,c.observe,0x392a2du,ebx+0x140u,3u);
                break;
            }
            const auto block=u32(c.memory,ebx+0x34u);
            store16(c.memory,c.observe,0x392ae1u,ebx+0x144u,pending-block);
            eax=block;
            store(c.memory,c.observe,0x392aebu,ebx+0xd8u,eax);
            store(c.memory,c.observe,0x392af1u,ebx+0xd4u,1u);
            return Input::available;
        }
        case 3:
            if(u16(c.memory,ebx+0x13eu)>u16(c.memory,ebx+0x13cu)) {
                if(!read_packed_prefix(c,false))return Input::rejected;
            } else store8(c.memory,c.observe,0x392a06u,ebx+0x140u,4u);
            break;
        case 4:
            edi=u32(c.memory,ebx+0xc8u);
            store(c.memory,c.observe,0x39294bu,ebx+0xd0u,0u);
            esi=ebx;
            store8(c.memory,c.observe,0x392954u,ebx+0x140u,0u);
            store8(c.memory,c.observe,0x39295bu,ebx+0x141u,0u);
            store(c.memory,c.observe,0x392962u,ebx+0xc8u,8u);
            c.push(0x39296cu,0x392971u);c.owner(0x39296cu,0x391f1au,0u);
            if(eax==unavailable)return Input::unavailable;
            logic_flags(c.abi,eax,4u);
            store(c.memory,c.observe,0x39297cu,ebx+0xc8u,edi);
            if(eax)return Input::rejected;
            break;
        default: {
            Flags flags;
            flags.increment(std::uint32_t(stage)-3u,4u,true);
            c.abi.eflags=(c.abi.eflags&~0x8d4u)|flags.bits();
            return Input::rejected;
        }
        }
    }
}

inline Input next_data(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    for(;;) {
        eax=std::uint32_t(u8(c.memory,ebx+0x141u))-1u;
        if(!eax)return packed_input(c);
        if(u32(c.memory,ebx+0xd8u))return Input::available;
        if(!u32(c.memory,ebx+0xd0u)) {
            edi=ebx+0xc8u;eax=u32(c.memory,edi);esi=ebx;
            store(c.memory,c.observe,0x3928beu,ebp+0x10u,eax);
            store(c.memory,c.observe,0x3928c1u,edi,8u);
            c.push(0x3928c7u,0x3928ccu);c.owner(0x3928c7u,0x391f1au,0u);
            if(eax==unavailable)return Input::unavailable;
            const auto packed=u8(c.memory,ebx+0x141u);
            ecx=u32(c.memory,ebp+0x10u);
            store(c.memory,c.observe,0x3928dfu,edi,ecx);
            if(packed==1u)continue;
            logic_flags(c.abi,eax,4u);
            if(eax)return Input::rejected;
        }
        if(u32(c.memory,ebx+0xd8u))return Input::available;
        ecx=ebx+0xd0u;eax=u32(c.memory,ecx);logic_flags(c.abi,eax,4u);
        if(!eax)return Input::rejected;
        edx=u32(c.memory,ebx+0x34u);
        store(c.memory,c.observe,0x392905u,ecx,eax-edx);
        store(c.memory,c.observe,0x392907u,ebx+0xd8u,edx);
        store(c.memory,c.observe,0x392af1u,ebx+0xd4u,1u);
        return Input::available;
    }
}

inline std::uint32_t deliver_data(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,ebx+0xd8u);
    compare_flags(c.abi,eax,cache_window);
    const auto count=std::min(eax,cache_window);
    if(eax<cache_window)store(c.memory,c.observe,0x392b08u,ebp-8u,eax);
    esi=u32(c.memory,ebp+8u);
    const auto cursor=u32(c.memory,ebx+0xccu);
    pcm_asf_packets::packet_read(c,ebx,esi,cursor,count,{0x392b0eu,0x392b0fu,0x392b12u,0x392b18u,0x392b1eu,0x392b1fu});
    const auto received=eax;
    if(received>count)throw FormatError("PCM cache returned more bytes than its input window admits");
    ecx=u32(c.memory,ebp+0xcu);
    store(c.memory,c.observe,0x392b27u,ecx,received);
    esi=u32(c.memory,esi);
    eax=u32(c.memory,ebp+0x14u);edx=received;edi=eax;
    auto remaining=received;
    for(;remaining>=4u;remaining-=4u,esi+=4u,edi+=4u)
        store(c.memory,c.observe,0x392b37u,edi,u32(c.memory,esi));
    for(;remaining;--remaining,++esi,++edi)
        store8(c.memory,c.observe,0x392b3eu,edi,u8(c.memory,esi));
    ecx=u32(c.memory,ebp+8u);
    store(c.memory,c.observe,0x392b43u,ecx,eax);
    eax=u32(c.memory,ebp+0xcu);ecx=u32(c.memory,eax);
    store(c.memory,c.observe,0x392b4au,ebx+0xccu,cursor+ecx);
    store(c.memory,c.observe,0x392b52u,ebx+0xd8u,u32(c.memory,ebx+0xd8u)-received);
    const auto protected_payload=u32(c.memory,ebx+0x150u);
    compare_flags(c.abi,protected_payload,0u);
    if(protected_payload)return read_failed;
    ebx+=0xd4u;
    const auto new_block=u32(c.memory,ebx);
    compare_flags(c.abi,new_block,0u);
    if(!new_block) {logic_flags(c.abi,0u,4u);return 0u;}
    store(c.memory,c.observe,0x392920u,ebx,0u);
    return read_failed;
}

// 392857 serves the WMA codec's callback with at most 128 original bytes.
// Its result 3 also marks the start of a new codec block after bytes have
// been copied. The caller consumes the returned byte count separately.
inline void read_codec_input(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392857u,ebp);ebp=esp;
    c.push(0x39285au,ecx);c.push(0x39285bu,ecx);
    c.push(0x39285cu,ebx);ebx=u32(c.memory,ebp+0x10u);edx=0;
    c.push(0x392864u,esi);c.push(0x392865u,edi);
    store(c.memory,c.observe,0x392866u,ebp-8u,cache_window);
    store(c.memory,c.observe,0x39286du,ebp-4u,0u);
    const auto output=u32(c.memory,ebp+8u),bytes=u32(c.memory,ebp+0xcu);
    if(ebx && output && bytes) {
        ecx=output;eax=bytes;
        store(c.memory,c.observe,0x39288cu,output,0u);
        store(c.memory,c.observe,0x39288eu,bytes,0u);
        switch(next_data(c)) {
        case Input::available:eax=deliver_data(c);break;
        case Input::unavailable:
            store(c.memory,c.observe,0x392ab9u,bytes,0u);
            eax=0;logic_flags(c.abi,eax,4u);break;
        case Input::rejected:eax=read_failed;break;
        }
        if(eax==read_failed) {c.push(0x392922u,read_failed);eax=c.pop();}
    } else {
        if(ebx)ecx=output;
        if(output)store(c.memory,c.observe,0x392b72u,output,0u);
        compare_flags(c.abi,bytes,0u);
        if(bytes)store(c.memory,c.observe,0x392b7bu,bytes,0u);
        eax=0x80070057u;
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_asf_input

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_asf_input_kernels() {
    static constexpr Kernel entries[]{
        {0x392857u,source_eligibility::run<pcm_asf_input::read_codec_input>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
