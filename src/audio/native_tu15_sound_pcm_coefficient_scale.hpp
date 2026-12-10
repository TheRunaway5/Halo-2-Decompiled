#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_coefficient_scale {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using pcm_bits::signed_word;

inline void returned_scalar(Floating &floating,Abi &abi,long double scalar,std::uint16_t status) {
    floating.push(scalar);
    abi.x87_status=std::uint16_t((abi.x87_status&~0x200u)|(status&0x200u));
}

// 3961B5 returns the coefficient gain in ST(0). Its three ranges use
// integer powers of two, the original table products, and the x87 power owner.
inline void gain(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x3961b5u,ebp);ebp=esp;
    const auto exponent=u32(memory,ebp+8u);
    ecx=exponent;compare_flags(abi,ecx,18u);
    long double scalar;
    std::uint16_t status;
    if(signed_word(exponent)<18) {
        Flags flags;
        flags.logic(ecx,4u);
        const bool inverse=signed_word(exponent)<0;
        if(inverse)ecx=flags.minus(0u,ecx,4u);
        ecx=flags.right(ecx,3u,4u,true);
        ecx=flags.increment(ecx,4u,false);
        eax=flags.shift(1u,ecx,4u);
        abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
        store(memory,observe,inverse?0x3961cfu:0x3961e3u,ebp+8u,eax);
        const auto denominator=signed_word(eax);
        Floating floating(abi,fp);
        if(inverse) {
            const auto numerator=f32(memory,0x421380u);
            asm volatile("fildl %2; fdivrs %3; fnstsw %1; fstpt %0"
                :"=m"(scalar),"=m"(status):"m"(denominator),"m"(numerator):"st");
        } else {
            const auto factor=f32(memory,0x42137cu);
            asm volatile("fildl %2; fmuls %3; fnstsw %1; fstpt %0"
                :"=m"(scalar),"=m"(status):"m"(denominator),"m"(factor):"st");
        }
        returned_scalar(floating,abi,scalar,status);
    } else {
        compare_flags(abi,ecx,146u);
        if(exponent<146u) {
            const auto coefficient=f32(memory,0x3a54c8u+exponent*4u);
            Flags flags;flags.load(abi.eflags);eax=flags.right(ecx,3u,4u,true);
            abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
            const auto factor=f32(memory,0x3a5710u+eax*4u);
            Floating floating(abi,fp);
            asm volatile("flds %2; fmuls %3; fnstsw %1; fstpt %0"
                :"=m"(scalar),"=m"(status):"m"(coefficient),"m"(factor):"st");
            returned_scalar(floating,abi,scalar,status);
        } else {
            {
                Floating floating(abi,fp);
                std::array<std::byte,8> bytes;
                memory.read(0x46a6b8u,bytes);
                floating.push(std::bit_cast<double>(bytes));
                const auto scale=f32(memory,0x46a12cu);
                const auto integer=signed_word(exponent);
                asm volatile("fildl %2; fmuls %3; fnstsw %1; fstpt %0"
                    :"=m"(scalar),"=m"(status):"m"(integer),"m"(scale):"st");
                returned_scalar(floating,abi,scalar,status);
            }
            c.push(0x39621du,0x396222u);c.owner(0x39621du,0x37cde8u,0u);
        }
    }
    ebp=c.pop();pop_return(memory,abi,4u);
}

// 396637 flags any nonzero coefficient in a selected first-frame channel.
inline void detect_nonzero_channel(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x396637u,ebp);ebp=esp;
    edx=u32(c.memory,ebp+0x10u);
    store(c.memory,c.observe,0x39663du,edx+0x28u,0u);
    const auto stage=u32(c.memory,ebp+0x14u);
    compare_flags(c.abi,stage,3u);
    if(stage==3u) {
        const auto selected=u32(c.memory,edx+0x24u);
        compare_flags(c.abi,selected,0u);
        if(selected) {
            ecx=u32(c.memory,ebp+8u);logic_flags(c.abi,ecx,4u);
            if(ecx) {
                eax=0;
                const auto count=u32(c.memory,ebp+0xcu);
                compare_flags(c.abi,count,eax);
                while(signed_word(eax)<signed_word(count)) {
                    const auto word=u32(c.memory,ecx+eax*4u);
                    compare_flags(c.abi,word,0u);
                    if(word) {
                        store(c.memory,c.observe,0x396669u,edx+0x28u,1u);
                        break;
                    }
                    ++eax;compare_flags(c.abi,eax,count);
                }
            }
        }
    }
    ebp=c.pop();pop_return(c.memory,c.abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_coefficient_scale
