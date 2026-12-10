#pragma once

#include "audio/native_tu15_sound_pcm_coefficient_scale.hpp"

namespace halo2::native_tu15_sound::pcm_channel_unpack {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::signed_word;
using pcm_bits::shift_left;
using pcm_bits::shift_right;

inline std::uint32_t arithmetic_right(std::uint32_t word,std::uint32_t count) {
    return std::uint32_t(signed_word(word)>>(count&31u));
}

// 39954B pulls one run/level/sign triplet from the channel's bit reader.
// A failed read leaves the escape state live for the packet continuation.
inline void read_run(M &memory,Abi &abi,FP,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x39954bu,ebp);ebp=esp;esp-=12u;
    c.push(0x399551u,ebx);c.push(0x399552u,esi);c.push(0x399553u,edi);
    edi=u32(memory,ebp+8u);ecx=u32(memory,edi+0x20u);esi=u32(memory,edi);eax=0;
    compare_flags(abi,ecx,eax);
    store(memory,observe,0x399560u,ebp-12u,eax);
    store(memory,observe,0x399563u,ebp-4u,eax);
    const auto reader=edi+0x30u;
    if(ecx==0u) {
        ebx=u32(memory,ebp+12u);
        ecx=ebp-12u;c.push(0x399578u,ecx);
        ecx=ebp-4u;c.push(0x39957cu,ecx);
        ecx=ebp+8u;eax=reader;
        c.push(0x399583u,ecx);c.push(0x399584u,eax);
        c.push(0x399585u,u32(memory,ebx+0x14u));
        store(memory,observe,0x399588u,ebp-8u,eax);
        c.push(0x39958bu,0x399590u);c.owner(0x39958bu,0x39c527u,20u);
        logic_flags(abi,eax,4u);
        if(signed_word(eax)>=0) {
            c.push(0x399598u,u32(memory,ebp+8u));c.push(0x39959bu,reader);
            c.push(0x39959eu,0x3995a3u);c.owner(0x39959eu,0x3972adu,8u);
            logic_flags(abi,eax,4u);
            if(signed_word(eax)>=0 && u32(memory,ebp-4u)!=0u) {
                const auto symbol=u32(memory,ebp-4u);
                compare_flags(abi,symbol,1u);
                if(symbol==1u) {
                    store16(memory,observe,0x399644u,esi+0x20u,0u);
                    store(memory,observe,0x399649u,esi+0x28u,0xffffffffu);
                    store(memory,observe,0x39964du,esi+0x2cu,0xffffffffu);
                    ecx=s16(memory,esi+0x74u);
                    Flags flags;edx=flags.minus(u32(memory,ebx+0x20u),ecx,4u);
                    edx=flags.increment(edx,4u,true);
                    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
                    store(memory,observe,0x39965bu,esi+0x1cu,edx);
                } else {
                    c.push(0x399660u,1u);c.push(0x399662u,reader);
                    c.push(0x399665u,0x39966au);c.owner(0x399665u,0x3972adu,8u);
                    logic_flags(abi,eax,4u);
                    if(signed_word(eax)>=0) {
                        edx=u32(memory,ebp-4u);
                        ecx=u16(memory,u32(memory,ebx+0x18u)+edx*2u-4u);
                        store(memory,observe,0x39967fu,esi+0x1cu,ecx);
                        ecx=u32(memory,ebx+0x1cu);low16(ecx,u16(memory,ecx+edx*2u-4u));
                        store16(memory,observe,0x39968du,esi+0x20u,ecx);
                        Flags flags;flags.load(abi.eflags);
                        ecx=flags.right(u32(memory,ebp-12u),31u,4u,false);
                        ecx=flags.increment(ecx,4u,true);
                        abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
                        store(memory,observe,0x399698u,esi+0x24u,ecx);
                    }
                }
                goto finish;
            }
        }
        if(signed_word(eax)<0)goto finish;
    } else {
        compare_flags(abi,ecx,3u);
        if(ecx!=3u)goto finish;
    }

    eax=0;
    store(memory,observe,0x3995b7u,edi+0x20u,3u);
    low16(eax,u16(memory,esi+0x314u)+u16(memory,esi+0x3cu));++eax;
    ebx=eax&0xffffu;eax=reader;
    c.push(0x3995d0u,ebx);c.push(0x3995d1u,eax);
    c.push(0x3995d2u,0x3995d7u);c.owner(0x3995d2u,0x39723eu,8u);
    logic_flags(abi,eax,4u);
    if(signed_word(eax)<0)goto finish;
    eax=ebp+8u;c.push(0x3995e2u,eax);c.push(0x3995e3u,ebx);
    eax=reader;c.push(0x3995e7u,eax);
    c.push(0x3995e8u,0x3995edu);c.owner(0x3995e8u,0x3973c5u,12u);
    logic_flags(abi,eax,4u);
    if(signed_word(eax)>=0) {
        const auto bits=u32(memory,ebp+8u);
        edx=(u16(memory,u32(memory,edi)+0x314u)+1u)&0xffffu;
        ebx=shift_right(bits,edx);
        c.push(0x39960au,32u);
        store16(memory,observe,0x39960cu,esi+0x20u,ebx);
        ecx=(bits&1u)-1u;
        store(memory,observe,0x399617u,esi+0x24u,ecx);
        const auto mask=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(
            std::uint16_t(shift_right(0xffffffffu,c.pop()-edx)))));
        edx=arithmetic_right(s16(memory,ebp+8u),1u);
        ecx=arithmetic_right(mask,1u)&edx&0x7fffffffu;
        store(memory,observe,0x399635u,esi+0x1cu,ecx);
        store(memory,observe,0x399638u,edi+0x20u,0u);
        logic_flags(abi,0u,4u);
    }
finish:
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(memory,abi,12u);
}

// 396226 returns one scale in ST(0), above any coefficient already staged.
inline void band_gain(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x396226u,ebp);ebp=esp;
    const auto channel=u32(memory,ebp+12u);
    const auto band=u32(memory,ebp+16u);
    const auto delta=u32(memory,channel+0x34u)-u32(memory,u32(memory,channel+4u)+band*4u);
    const auto index=signed_word(delta)<72?delta:71u;
    Flags flags;
    ecx=flags.right(index,2u,4u,true);
    edx=flags.increment(0u,4u,false);
    edx=flags.shift(edx,ecx,4u);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    store(memory,observe,0x39624au,ebp+12u,edx);
    const auto divisor=signed_word(edx);
    const auto numerator=f32(memory,0x3a5328u+index*4u);
    eax=u32(memory,ebp+8u);
    const auto base=f32(memory,eax);
    {
        Floating floating(abi,fp);
        long double scaled;
        std::uint16_t status;
        asm volatile("fildl %2; fdivrs %3; fmuls %4; fnstsw %1; fstpt %0"
            :"=m"(scaled),"=m"(status):"m"(divisor),"m"(numerator),"m"(base):"st");
        pcm_coefficient_scale::returned_scalar(floating,abi,scaled,status);
    }
    ebp=c.pop();pop_return(memory,abi,12u);
}

struct Unpack {
    Call &call;
    FP fp;

    void load_level(std::uint32_t slot,std::uint32_t instruction) {
        auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=call.abi.gp;
        eax=s16(call.memory,esi+0x20u);
        store(call.memory,call.observe,instruction,slot,eax);
        const auto level=signed_word(eax);
        const auto gain=f32(call.memory,ebp+8u);
        Floating floating(call.abi,fp);
        long double scaled;
        std::uint16_t status;
        asm volatile("fildl %2; fmuls %3; fnstsw %1; fstpt %0"
            :"=m"(scaled),"=m"(status):"m"(level),"m"(gain):"st");
        pcm_coefficient_scale::returned_scalar(floating,call.abi,scaled,status);
    }

    void round_level(std::uint32_t site,std::uint32_t address,bool negate=false) {
        Floating floating(call.abi,fp);
        auto scalar=floating.pop();
        if(negate)scalar=-scalar;
        const auto rounded=floating.store_single(scalar);
        store(call.memory,call.observe,site,address,std::bit_cast<std::uint32_t>(rounded));
    }

    bool next_run(std::uint32_t site) {
        auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=call.abi.gp;
        call.push(site,site+6u);
        call.owner(site,u32(call.memory,esi+0x3f4u),12u);
        logic_flags(call.abi,eax,4u);
        store(call.memory,call.observe,site+8u,ebp-0x14u,eax);
        return signed_word(eax)>=0;
    }

    void gain_arguments(std::uint32_t site) {
        const auto &gp=call.abi.gp;
        call.push(site,gp[7]);
        call.push(site+1u,u32(call.memory,gp[5]+16u));
        call.push(site+4u,gp[6]);
    }

    void update_gain(std::uint32_t site) {
        call.push(site,site+5u);call.owner(site,0x396226u,12u);
        round_level(site+5u,call.abi.gp[5]+8u);
    }

    void advance_bin(std::uint32_t site) {
        auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=call.abi.gp;
        low16(eax,u16(call.memory,esi+0x1cu)+1u);
        store16(call.memory,call.observe,site,esi+0x74u,u16(call.memory,esi+0x74u)+eax);
        edx=s16(call.memory,esi+0x74u);
    }
};

// 396260 merges the entropy runs and scale bands. The bin at a band's end
// uses its old gain before ST(0)'s replacement is rounded for the next band.
inline void unpack(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    Unpack decoder{c,fp};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x396260u,ebp);ebp=esp;esp-=0x18u;
    eax=u32(memory,u32(memory,ebp+16u)+0x30u);
    c.push(0x39626cu,esi);esi=u32(memory,ebp+8u);
    c.push(0x396270u,edi);edi=u32(memory,esi+0x7cu);
    logic_flags(abi,edi,4u);
    const auto bins=eax;
    store(memory,observe,0x396276u,ebp-0x10u,bins);
    if(signed_word(edi)>0) {
        eax=u32(memory,esi+0x70u);ecx=u32(memory,esi+0x178u+eax*4u);
        logic_flags(abi,ecx,4u);
    }
    if(signed_word(edi)<=0 || signed_word(ecx)<=0) {
        eax=0x80040002u;
        store(memory,observe,0x396289u,ebp-0x14u,eax);
        edi=c.pop();esi=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,16u);
        return;
    }

    const auto ratio=std::uint32_t(signed_word(edi<<12u)/signed_word(ecx));
    const auto shift=ratio>1u?std::bit_width(ratio)-1u:0u;
    store(memory,observe,0x39629du,ebp-12u,0u);
    c.push(0x3962a1u,ebx);
    store(memory,observe,0x3962a7u,ebp-0x18u,ratio);
    for(unsigned n=1;n<=shift;++n)store(memory,observe,0x3962acu,ebp-12u,n);
    const auto window=std::uint32_t(signed_word(u32(memory,esi+0x31cu))/signed_word(edi));
    const auto table=window>1u?std::bit_width(window)-1u:0u;
    const auto edges=u32(memory,esi+0x3b0u)+table*0x68u;
    store(memory,observe,0x3962e7u,ebp-4u,edges);
    eax=u32(memory,u32(memory,esi+0x3acu)+table*4u);
    edx=u32(memory,ebp+16u);ebx=ratio;edi=0;
    store16(memory,observe,0x396314u,esi+0x20u,0u);
    const auto bands=eax;
    store(memory,observe,0x396318u,ebp-8u,bands);
    eax=u32(memory,edx+0x20u)-1u;
    store(memory,observe,0x39631fu,esi+0x28u,eax);
    store(memory,observe,0x396322u,esi+0x2cu,0xffffffffu);
    ecx=arithmetic_right(s16(memory,esi+0x74u)*ratio,12u);
    eax=edges+4u;
    compare_flags(abi,ecx,u32(memory,eax));
    while(signed_word(ecx)>=signed_word(u32(memory,eax))) {
        eax+=4u;++edi;compare_flags(abi,ecx,u32(memory,eax));
    }
    c.push(0x39634cu,u32(memory,ebp+20u));c.push(0x39634fu,edx);
    c.push(0x396350u,u32(memory,ebp+12u));
    if(!decoder.next_run(0x396353u))goto finish;
    decoder.advance_bin(0x39636au);
    compare_flags(abi,edx,u32(memory,esi+0x28u));
    while(signed_word(edx)<signed_word(u32(memory,esi+0x28u))) {
        compare_flags(abi,edi,bands);
        if(signed_word(edi)>=signed_word(bands))break;
        ecx=edges+edi*4u+4u;
        eax=arithmetic_right(edx*ratio,12u);
        compare_flags(abi,eax,u32(memory,ecx));
        while(signed_word(eax)>=signed_word(u32(memory,ecx))) {
            ecx+=4u;++edi;compare_flags(abi,eax,u32(memory,ecx));
        }
        compare_flags(abi,edi,bands);
        if(signed_word(edi)>=signed_word(bands))break;
        const auto previous_edge=u32(memory,esi+0x2cu);
        compare_flags(abi,edx,previous_edge);
        decoder.gain_arguments(0x3963b5u);
        if(edx==previous_edge) {
            decoder.load_level(ebp-0x14u,0x3963c0u);
            decoder.update_gain(0x3963c9u);
        } else {
            decoder.update_gain(0x3963d3u);
            decoder.load_level(ebp-0x14u,0x3963dfu);
        }
        eax=shift;ecx=12u;c.push(0x3963ebu,12u);ecx=c.pop();
        const auto edge=u32(memory,edges+edi*4u+4u);
        if(shift>12u) {
            ecx=shift-12u;edx=arithmetic_right(shift_left(1u,shift-13u)+edge,ecx);
            store(memory,observe,0x396406u,esi+0x2cu,edx);
        } else {
            ecx=12u-shift;eax=shift_left(edge,ecx);
            store(memory,observe,0x396416u,esi+0x2cu,eax);
        }
        ecx=u32(memory,esi+0x2cu)-1u;
        store(memory,observe,0x396419u,esi+0x2cu,ecx);
        eax=u32(memory,esi+0x28u);
        compare_flags(abi,ecx,eax);
        if(signed_word(ecx)>signed_word(eax))store(memory,observe,0x396426u,esi+0x2cu,eax);
        for(;;) {
            const auto sign=u32(memory,esi+0x24u);
            compare_flags(abi,sign,0u);
            c.push(0x396431u,u32(memory,ebp+20u));eax=s16(memory,esi+0x74u);
            c.push(0x396438u,u32(memory,ebp+16u));ecx=bins;
            c.push(0x39643eu,u32(memory,ebp+12u));
            decoder.round_level(0x396441u,ecx+eax*4u,sign!=0u);
            if(!decoder.next_run(0x396444u))goto finish;
            decoder.advance_bin(0x39645bu);
            compare_flags(abi,edx,u32(memory,esi+0x2cu));
            if(signed_word(edx)>=signed_word(u32(memory,esi+0x2cu)))break;
            decoder.load_level(ebp-0x14u,0x39646cu);
        }
        eax=edx;++edi;
        compare_flags(abi,eax,u32(memory,esi+0x28u));
    }
    eax=s16(memory,esi+0x74u);ebx=eax;
    compare_flags(abi,ebx,u32(memory,esi+0x28u));
    if(ebx==u32(memory,esi+0x28u)) {
        compare_flags(abi,ebx,u32(memory,esi+0x2cu));
        if(signed_word(ebx)>=signed_word(u32(memory,esi+0x2cu))) {
            ecx=edi-1u;
            compare_flags(abi,ecx,bands);
            if(signed_word(ecx)<signed_word(bands)) {
                eax=arithmetic_right(eax*ratio,12u);
                do {
                    edx=edges;compare_flags(abi,eax,u32(memory,edx+edi*4u));
                    if(signed_word(eax)<signed_word(u32(memory,edx+edi*4u)))break;
                    ++edi;++ecx;compare_flags(abi,ecx,bands);
                }while(signed_word(ecx)<signed_word(bands));
            }
            --edi;compare_flags(abi,edi,bands);
            if(signed_word(edi)<=signed_word(bands)) {
                decoder.gain_arguments(0x3964b9u);decoder.update_gain(0x3964beu);
            }
        }
        const auto sign=u32(memory,esi+0x24u);
        compare_flags(abi,sign,0u);
        decoder.load_level(ebp+16u,0x3964ceu);
        eax=bins;
        decoder.round_level(0x3964deu,eax+ebx*4u,sign!=0u);
    }
    {
        const auto step=(abi.eflags&0x400u)?std::uint32_t(-4):4u;
        ecx=u32(memory,esi+0x324u);
        if(signed_word(ecx)>0) {
            edi=bins;
            for(;ecx;--ecx,edi+=step)store(memory,observe,0x3964f0u,edi,0u);
        }
        edx=u32(memory,esi+0x328u);
        ecx=u32(memory,esi+0x60u);
        esi=bins;edi=esi+edx*4u;edx=(ecx-edx)<<2u;ecx=edx>>2u;eax=0;
        for(;ecx;--ecx,edi+=step)store(memory,observe,0x39650du,edi,0u);
        ecx=edx&3u;logic_flags(abi,ecx,4u);
    }
finish:
    ebx=c.pop();eax=u32(memory,ebp-0x14u);edi=c.pop();esi=c.pop();
    esp=ebp;ebp=c.pop();pop_return(memory,abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_channel_unpack

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_channel_unpack_kernels() {
    using namespace pcm_channel_unpack;
    static constexpr Kernel kernels[]{
        {0x396226u,band_gain,{0xf9u,0u,0xffu}},
        {0x396260u,unpack,{0xf9u,0u,0xffu},true},
        {0x39954bu,read_run,{0xf9u,0u,0xffu},true},
    };
    return kernels;
}
}
