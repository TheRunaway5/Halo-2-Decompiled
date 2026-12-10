#pragma once

#include "audio/native_tu15_sound_eligibility.hpp"

namespace halo2::native_tu15_sound::pcm_bits {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;

constexpr std::uint32_t short_input=0x80040004u,packet_discontinuity=0x80040001u;
constexpr std::uint32_t fill_threshold=24u;

inline std::uint32_t shift_left(std::uint32_t value,std::uint32_t bits) {return value<<(bits&31u);}
inline std::uint32_t shift_right(std::uint32_t value,std::uint32_t bits) {return value>>(bits&31u);}
inline std::uint32_t packet_word(const M &memory,std::uint32_t p) {
    return (std::uint32_t(u8(memory,p))<<24u)|(std::uint32_t(u8(memory,p+1u))<<16u)|
        (std::uint32_t(u8(memory,p+2u))<<8u)|u8(memory,p+3u);
}

inline unsigned packet_header_bits(const M &memory,std::uint32_t reader) {
    const auto workspace=u32(memory,u32(memory,reader+8u));
    return u32(memory,workspace+0x64u)?std::uint8_t(u8(memory,workspace+8u)+11u):0u;
}

inline std::uint32_t packet_bits_mask(std::uint32_t width) {
    // Original 39C910 contains the 33 consecutive masks for widths 0 to 32.
    if(width>32u)throw FormatError("WMA bit count exceeds the packet mask table");
    return width==32u?0xffffffffu:(1u<<width)-1u;
}

inline std::uint32_t trailing_byte(std::uint32_t byte,std::uint32_t skip) {
    return (shift_left(byte,skip)&0xffu)>>skip;
}

inline std::int32_t signed_word(std::uint32_t value) {return std::bit_cast<std::int32_t>(value);}

// A new packet publishes its reservoir start for 3970DA. Packet readers with
// a sequence field also strip the codec's configured packet prefix.
inline bool begin_packet(Call &c,std::uint32_t &skipped) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto header_bits=packet_header_bits(c.memory,esi);
    store(c.memory,c.observe,0x396ff4u,ebp-8u,header_bits);
    store(c.memory,c.observe,0x396ff8u,esi+0xcu,0u);
    c.push(0x396ffcu,8u);ecx=c.pop();
    skipped=header_bits%8u;
    eax=u32(c.memory,ebx);
    store(c.memory,c.observe,0x39700du,ebp-4u,skipped);
    edx=u8(c.memory,eax+3u);
    const auto header=packet_word(c.memory,eax);
    store(c.memory,c.observe,0x39701fu,esi+0xcu,header);
    const auto header_bytes=header_bits/8u;
    store(c.memory,c.observe,0x397028u,edi,u32(c.memory,edi)-header_bytes);
    const auto last_sequence=u32(c.memory,esi+0x28u);
    store(c.memory,c.observe,0x39702fu,ebx,eax+header_bytes);
    const auto sequence=header>>28u;
    store(c.memory,c.observe,0x39703bu,esi+0x28u,sequence);
    if(u32(c.memory,esi+0x30u))store(c.memory,c.observe,0x39707du,esi+0x30u,0u);
    else if(const auto delta=sequence-last_sequence;delta!=1u && delta+16u!=1u) {
        eax=u32(c.memory,ebp+0xcu);
        store(c.memory,c.observe,0x397052u,eax,0u);
        store(c.memory,c.observe,0x39705bu,ebx,u32(c.memory,esi+0x10u)+4u);
        store(c.memory,c.observe,0x397063u,edi,u32(c.memory,esi+0x14u)-4u);
        store(c.memory,c.observe,0x397068u,esi+0x20u,header);
        c.push(0x39706bu,32u);eax=c.pop();
        compare_flags(c.abi,eax,header_bits);
        store(c.memory,c.observe,0x397071u,ebp+8u,packet_discontinuity);
        store(c.memory,c.observe,0x397078u,esi+0x24u,eax-header_bits);
        ecx=last_sequence;
        return false;
    }
    ecx=0;
    return true;
}

inline void fill_reservoir(Call &c,std::uint32_t skipped) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    auto remaining=u32(c.memory,edi);
    compare_flags(c.abi,remaining,0u);
    while(signed_word(remaining)>0) {
        const auto bits=u32(c.memory,esi+0x24u);
        compare_flags(c.abi,bits,fill_threshold);
        store(c.memory,c.observe,0x39708du,ebp-8u,bits);
        if(bits>fill_threshold)break;
        const auto cursor=u32(c.memory,ebx);
        const auto byte=u8(c.memory,cursor);
        store(c.memory,c.observe,0x39709au,ebx,cursor+1u);
        store(c.memory,c.observe,0x39709cu,edi,--remaining);
        c.push(0x39709eu,8u);ecx=c.pop();
        edx=shift_left(u32(c.memory,esi+0x20u),ecx-skipped)|trailing_byte(byte,skipped);
        ecx=skipped;
        store(c.memory,c.observe,0x3970a9u,ebp-4u,0u);
        store(c.memory,c.observe,0x3970beu,esi+0x20u,edx);
        store(c.memory,c.observe,0x3970c1u,esi+0x24u,bits-skipped+8u);
        skipped=0;
        compare_flags(c.abi,remaining,0u);
    }
    eax=remaining;ecx=u32(c.memory,ebp+0xcu);
    store(c.memory,c.observe,0x3970ceu,ecx,eax);
}

// 396F4E reads through the registered callback and fills the WMA reservoir.
// A positive callback status of 3 marks the first bytes of a new packet.
inline void refill(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x396f4eu,ebp);ebp=esp;c.push(0x396f51u,ecx);c.push(0x396f52u,ecx);
    store(c.memory,c.observe,0x396f53u,ebp-4u,0u);
    logic_flags(c.abi,0u,4u);
    c.push(0x396f57u,ebx);c.push(0x396f58u,esi);esi=u32(c.memory,ebp+8u);c.push(0x396f5cu,edi);
    eax=esi+0x34u;c.push(0x396f60u,eax);c.push(0x396f61u,u32(c.memory,esi+4u));
    edi=esi+0x1cu;c.push(0x396f67u,edi);ebx=esi+0x18u;c.push(0x396f6bu,ebx);
    c.push(0x396f6cu,0x396f6eu);c.owner(0x396f6cu,u32(c.memory,esi),16u);
    ecx=0;compare_flags(c.abi,eax,0u);
    const auto status=eax;
    store(c.memory,c.observe,0x396f72u,ebp+8u,status);
    if(signed_word(status)>=0) {
        store(c.memory,c.observe,0x396f7eu,ebx,esi+0x34u);
        const auto remaining=u32(c.memory,edi);
        const auto codec=u32(c.memory,esi+8u);
        compare_flags(c.abi,remaining,0u);
        if(!remaining) {
            store(c.memory,c.observe,0x396f90u,codec+0x28u,1u);
            store(c.memory,c.observe,0x396f9au,u32(c.memory,ebp+0xcu),0u);
            store(c.memory,c.observe,0x396f9cu,ebp+8u,0u);
        } else {
            const bool new_packet=status==3u;
            edx=codec;
            store(c.memory,c.observe,0x396fa9u,codec+0x28u,0u);
            if(new_packet) {
                store(c.memory,c.observe,0x396fb0u,esi+0x10u,u32(c.memory,ebx));
                edx=remaining;
                store(c.memory,c.observe,0x396fb5u,esi+0x14u,edx);
            }
            const bool sequence_mode=u32(c.memory,esi+0x2cu)!=0u;
            std::uint32_t skipped=0;
            if(new_packet && !sequence_mode)
                store(c.memory,c.observe,0x396fceu,esi+0xcu,(u32(c.memory,esi+0xcu)+1u)&0x3ffu);
            if(!(new_packet && sequence_mode) || begin_packet(c,skipped))fill_reservoir(c,skipped);
        }
    }
    eax=u32(c.memory,ebp+8u);edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

// 3970DA resumes from the saved prefix of the current packet.
inline void rewind_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3970dau,ebx);c.push(0x3970dbu,esi);esi=u32(c.memory,esp+0xcu);c.push(0x3970e9u,edi);
    const auto bits=packet_header_bits(c.memory,esi);
    c.push(0x3970f8u,8u);ecx=c.pop();edx=bits%8u;
    const auto cursor=u32(c.memory,esi+0x10u)+bits/8u;
    const auto remaining=u32(c.memory,esi+0x14u)-bits/8u;
    store(c.memory,c.observe,0x39710bu,esi+0x18u,cursor);
    store(c.memory,c.observe,0x397110u,esi+0x1cu,remaining);
    const auto byte=u8(c.memory,cursor);
    store(c.memory,c.observe,0x397117u,esi+0x1cu,remaining-1u);
    store(c.memory,c.observe,0x39711au,esi+0x18u,cursor+1u);
    c.push(0x39711du,8u);ecx=edx;
    store(c.memory,c.observe,0x39712au,esi+0x20u,trailing_byte(byte,edx));
    eax=c.pop();compare_flags(c.abi,eax,edx);eax-=edx;
    edi=c.pop();store(c.memory,c.observe,0x397131u,esi+0x24u,eax);
    esi=c.pop();ebx=c.pop();pop_return(c.memory,c.abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_bits
