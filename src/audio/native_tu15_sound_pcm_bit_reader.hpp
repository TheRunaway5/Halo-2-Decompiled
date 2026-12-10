#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_bits {

inline void invoke_refill(Call &c,std::uint32_t first_push,std::uint32_t site) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebp+8u;
    c.push(first_push,eax);c.push(first_push+1u,esi);
    c.push(site,site+5u);c.owner(site,0x396f4eu,8u);
    logic_flags(c.abi,eax,4u);
}

// 397139, 3971BA and 3972AD have the same buffered-byte loop. Each keeps
// its own instruction addresses for the stores and the live refill call.
inline void top_up(Call &c,std::uint32_t entry) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=0;
    auto bits=u32(c.memory,esi+0x24u);
    compare_flags(c.abi,bits,fill_threshold);
    if(bits>fill_threshold)return;

    c.push(entry+0x0fu,ebx);c.push(entry+0x10u,edi);
    while(bits<=fill_threshold) {
        edx=u32(c.memory,esi+0x1cu);logic_flags(c.abi,edx,4u);
        if(signed_word(edx)<=0)break;
        edi=u32(c.memory,esi+0x20u)<<8u;
        store(c.memory,c.observe,entry+0x18u,esi+0x20u,edi);
        ecx=u32(c.memory,esi+0x18u);
        ebx=u8(c.memory,ecx)|edi;
        bits+=8u;
        store(c.memory,c.observe,entry+0x25u,esi+0x24u,bits);
        store(c.memory,c.observe,entry+0x2du,esi+0x20u,ebx);
        store(c.memory,c.observe,entry+0x30u,esi+0x18u,++ecx);
        store(c.memory,c.observe,entry+0x33u,esi+0x1cu,--edx);
    }
    compare_flags(c.abi,bits,fill_threshold);
    edi=c.pop();ebx=c.pop();
    if(bits>fill_threshold)return;
    const auto remaining=u32(c.memory,esi+0x1cu);
    compare_flags(c.abi,remaining,0u);
    if(signed_word(remaining)<=0)invoke_refill(c,entry+0x4du,entry+0x4fu);
}

inline std::uint32_t left_aligned(Call &c,std::uint32_t remaining) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto bits=u32(c.memory,esi+0x24u);
    esi=shift_right(u32(c.memory,esi+0x20u),bits-remaining);
    const auto unaligned=esi;
    ecx=32u-remaining;
    compare_flags(c.abi,32u,remaining);
    if(ecx&31u) {
        Flags flags;
        esi=flags.shift(unaligned,ecx,4u);
        c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    }
    return esi;
}

// The two peek entries publish left-aligned bits. The forgiving entry
// clamps the request to available bits and the strict entry returns short input.
template<bool Strict> inline void peek(Call &c) {
    constexpr auto entry=Strict?0x3971bau:0x397139u;
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(entry,ebp);ebp=esp;c.push(entry+3u,esi);esi=u32(c.memory,ebp+8u);
    top_up(c,entry);
    if(signed_word(eax)>=0) {
        const auto bits=u32(c.memory,esi+0x24u);
        edx=u32(c.memory,ebp+0xcu);
        if constexpr(!Strict)edx=std::min(edx,bits);
        compare_flags(c.abi,bits,edx);
        if(Strict && bits<edx)eax=short_input;
        else {
            c.push(Strict?0x39722du:0x3971a9u,32u);ecx=c.pop();
            const auto value=left_aligned(c,edx);
            ecx=u32(c.memory,ebp+0x10u);
            store(c.memory,c.observe,Strict?0x397237u:0x3971b3u,ecx,value);
        }
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,12u);
}

// 3972AD drops bits already present in the reservoir.
inline void consume(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3972adu,ebp);ebp=esp;c.push(0x3972b0u,esi);esi=u32(c.memory,ebp+8u);
    top_up(c,0x3972adu);
    if(signed_word(eax)>=0) {
        ecx=u32(c.memory,esi+0x24u);
        const auto count=u32(c.memory,ebp+0xcu);
        compare_flags(c.abi,count,ecx);
        if(count>ecx)eax=short_input;
        else {
            compare_flags(c.abi,ecx,count);ecx-=count;
            store(c.memory,c.observe,0x397310u,esi+0x24u,ecx);
        }
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

// 39723E checks the combined reservoir and buffered input extent.
inline void ensure_bits(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39723eu,ebp);ebp=esp;c.push(0x397241u,esi);esi=u32(c.memory,ebp+8u);
    ecx=u32(c.memory,esi+0x24u);edx=ecx+u32(c.memory,esi+0x1cu)*8u;
    eax=0;
    const auto count=u32(c.memory,ebp+0xcu);
    compare_flags(c.abi,count,edx);
    if(count>edx) {
        compare_flags(c.abi,ecx,fill_threshold);
        if(ecx<=fill_threshold) {
            c.push(0x39725au,edi);
            while(u32(c.memory,esi+0x24u)<=fill_threshold) {
                ecx=u32(c.memory,esi+0x1cu);logic_flags(c.abi,ecx,4u);
                if(signed_word(ecx)<=0)break;
                edx=u32(c.memory,esi+0x20u)<<8u;
                store(c.memory,c.observe,0x397262u,esi+0x20u,edx);
                eax=u32(c.memory,esi+0x18u);edi=u8(c.memory,eax);
                const auto bits=u32(c.memory,esi+0x24u)+8u;
                store(c.memory,c.observe,0x39726fu,esi+0x24u,bits);
                store(c.memory,c.observe,0x397277u,esi+0x20u,edi|=edx);
                store(c.memory,c.observe,0x39727au,esi+0x18u,++eax);
                store(c.memory,c.observe,0x39727du,esi+0x1cu,--ecx);
                compare_flags(c.abi,bits,fill_threshold);
            }
            edi=c.pop();
        }
        invoke_refill(c,0x39728au,0x39728cu);
    }
    if(signed_word(eax)>=0) {
        edx=u32(c.memory,esi+0x24u);
        ecx=edx+u32(c.memory,esi+0x1cu)*8u;
        compare_flags(c.abi,count,ecx);
        if(count>ecx)eax=short_input;
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

// 39731F assembles the rest of a read spanning the callback boundary.
inline void read_across_refill(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39731fu,ebp);ebp=esp;c.push(0x397322u,ebx);c.push(0x397323u,esi);
    esi=u32(c.memory,ebp+8u);ebx=0;logic_flags(c.abi,ebx,4u);c.push(0x397329u,edi);
    auto bits=0u;
    store(c.memory,c.observe,0x39732au,esi+0x20u,0u);
    store(c.memory,c.observe,0x39732du,esi+0x24u,0u);
    for(;;) {
        const auto remaining=u32(c.memory,esi+0x1cu);
        compare_flags(c.abi,remaining,0u);
        if(signed_word(remaining)<=0)break;
        ecx=u32(c.memory,esi+0x20u)<<8u;
        store(c.memory,c.observe,0x397332u,esi+0x20u,ecx);
        eax=u32(c.memory,esi+0x18u);edx=u8(c.memory,eax)|ecx;
        store(c.memory,c.observe,0x397342u,esi+0x1cu,remaining-1u);
        bits+=8u;
        store(c.memory,c.observe,0x397345u,esi+0x24u,bits);
        store(c.memory,c.observe,0x397349u,esi+0x20u,edx);
        store(c.memory,c.observe,0x39734cu,esi+0x18u,++eax);
    }
    invoke_refill(c,0x397357u,0x397359u);
    edi=u32(c.memory,ebp+0x10u);
    const auto mask=packet_bits_mask(edi);
    bits=u32(c.memory,esi+0x24u);
    if(signed_word(eax)>=0 && u32(c.memory,ebp+8u)) {
        while(bits<edi) {
            edx=u32(c.memory,esi+0x20u)<<8u;
            store(c.memory,c.observe,0x39736cu,esi+0x20u,edx);
            ecx=u32(c.memory,esi+0x18u);
            ebx=u8(c.memory,ecx)|edx;
            store(c.memory,c.observe,0x39737cu,esi+0x1cu,u32(c.memory,esi+0x1cu)-1u);
            bits+=8u;
            store(c.memory,c.observe,0x39737fu,esi+0x24u,bits);
            store(c.memory,c.observe,0x397383u,esi+0x20u,ebx);
            store(c.memory,c.observe,0x397386u,esi+0x18u,++ecx);
        }
    }
    ebx=bits-edi;
    edx=shift_right(u32(c.memory,esi+0x20u),ebx)&mask;
    const auto prefix=u32(c.memory,ebp+0xcu);
    store(c.memory,c.observe,0x3973aau,ebp+8u,prefix);
    ecx=u32(c.memory,ebp+0x14u);
    store(c.memory,c.observe,0x3973b7u,esi+0x24u,ebx);
    edx|=shift_left(prefix,edi);logic_flags(c.abi,edx,4u);
    edi=c.pop();esi=c.pop();
    store(c.memory,c.observe,0x3973beu,ecx,edx);
    ebx=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,16u);
}

inline void read_buffered_word(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto rest=u32(c.memory,ebp+8u);
    const auto cursor=u32(c.memory,esi+0x18u);
    c.push(0x397454u,ebx);
    c.push(0x39745cu,32u);
    store(c.memory,c.observe,0x397467u,esi+0x1cu,ecx-4u);
    ecx=c.pop()-rest;
    edx=packet_word(c.memory,cursor);
    store(c.memory,c.observe,0x397473u,esi+0x20u,edx);
    edx=shift_right(edx,ecx);
    store(c.memory,c.observe,0x397478u,esi+0x24u,ecx);
    ecx=rest;
    store(c.memory,c.observe,0x397483u,esi+0x18u,cursor+4u);
    edx|=shift_left(edi,rest);
    store(c.memory,c.observe,0x39748bu,u32(c.memory,ebp+0x10u),edx);
    eax=0;logic_flags(c.abi,eax,4u);ebx=c.pop();
}

inline void read_bits(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3973c5u,ebp);ebp=esp;c.push(0x3973c8u,esi);esi=u32(c.memory,ebp+8u);
    const auto count=u32(c.memory,ebp+0xcu);
    const auto mask=packet_bits_mask(count);
    const auto initial_bits=u32(c.memory,esi+0x24u);
    compare_flags(c.abi,initial_bits,fill_threshold);
    bool can_read=true;
    if(initial_bits<=fill_threshold) {
        const auto buffered=u32(c.memory,esi+0x1cu);
        compare_flags(c.abi,buffered,0u);
        if(signed_word(buffered)<=0) {
            invoke_refill(c,0x3973dbu,0x3973ddu);
            can_read=signed_word(eax)>=0;
        }
    }
    if(can_read) {
        ecx=u32(c.memory,esi+0x1cu);eax=count;
        const auto bits=u32(c.memory,esi+0x24u);
        edx=ecx*8u;
        if(edx<count)edx+=bits;
        if(edx<count) {
            logic_flags(c.abi,0u,4u);
            store(c.memory,c.observe,0x397406u,u32(c.memory,ebp+0x10u),0u);
            eax=short_input;
        } else if(count<=bits) {
            ecx=bits-count;
            edx=shift_right(u32(c.memory,esi+0x20u),ecx)&mask;
            store(c.memory,c.observe,0x397423u,esi+0x24u,ecx);
            store(c.memory,c.observe,0x397430u,u32(c.memory,ebp+0x10u),edx);
            eax=0;logic_flags(c.abi,eax,4u);
        } else {
            c.push(0x397436u,edi);
            edi=u32(c.memory,esi+0x20u)&packet_bits_mask(bits);
            edx=bits;eax=count-bits;compare_flags(c.abi,ecx,4u);
            store(c.memory,c.observe,0x397446u,ebp+8u,eax);
            if(signed_word(ecx)>=4)read_buffered_word(c);
            else {
                c.push(0x397492u,u32(c.memory,ebp+0x10u));c.push(0x397495u,eax);
                c.push(0x397496u,edi);c.push(0x397497u,esi);
                c.push(0x397498u,0x39749du);c.owner(0x397498u,0x39731fu,16u);
            }
            edi=c.pop();
        }
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,12u);
}
} // namespace halo2::native_tu15_sound::pcm_bits

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_bit_reader_kernels() {
    using namespace pcm_bits;
    static constexpr Kernel entries[]{
        {0x396f4eu,source_eligibility::run<refill>,{0xf9u,0u,0xffu},true},
        {0x3970dau,source_eligibility::run<rewind_packet>},
        {0x397139u,source_eligibility::run<peek<false>>,{0xf9u,0u,0xffu},true},
        {0x3971bau,source_eligibility::run<peek<true>>,{0xf9u,0u,0xffu},true},
        {0x39723eu,source_eligibility::run<ensure_bits>,{0xf9u,0u,0xffu},true},
        {0x3972adu,source_eligibility::run<consume>,{0xf9u,0u,0xffu},true},
        {0x39731fu,source_eligibility::run<read_across_refill>,{0xf9u,0u,0xffu},true},
        {0x3973c5u,source_eligibility::run<read_bits>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
