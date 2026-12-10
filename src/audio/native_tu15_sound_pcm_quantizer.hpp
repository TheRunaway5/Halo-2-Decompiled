#pragma once

#include "audio/native_tu15_sound_pcm_bands.hpp"
#include "audio/native_tu15_sound_pcm_workspace.hpp"

namespace halo2::native_tu15_sound::pcm_quantizer {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using pcm_bands::signed_value;

inline unsigned compare_ratio(Floating &fp,float lhs,float rhs) {
    const auto result=physics_solver_detail::compare(lhs,rhs);
    fp.a.x87_status=std::uint16_t((fp.a.x87_status&~0x4700u)|(result&0x4500u));
    return result&0x4500u;
}

inline void publish_cutoff(Call &c,Floating &fp,std::uint32_t work,float half_rate,
    std::uint32_t factor,std::uint32_t site) {
    const auto weight=f32(c.memory,factor);
    long double limit;
    asm volatile("flds %1\n\tfmuls %2\n\tfstpt %0":"=m"(limit):"m"(half_rate),"m"(weight):"st");
    store(c.memory,c.observe,site,work+0x3bcu,std::bit_cast<std::uint32_t>(fp.store_single(limit)));
    if(site==0x39a790u)fp.clear_c1();
}

// The authored frequency cutoff and quantizer switch depend on codec
// version, rate band and the mono or stereo-weighted bitrate ratio.
inline bool choose_cutoff(Call &c,Floating &fp,std::uint32_t work,std::int32_t rate,float half_rate,
    bool version_one) {
    const auto mono=f32(c.memory,work+0x34u),weighted=f32(c.memory,work+0x38u);
    const auto mono_cmp=[&](std::uint32_t threshold) {return compare_ratio(fp,mono,f32(c.memory,threshold));};
    const auto weighted_less=[&](std::uint32_t threshold) {return bool(compare_ratio(fp,weighted,f32(c.memory,threshold))&0x100u);};
    const auto disable=[&] {store(c.memory,c.observe,0x39a728u,work+0x30u,0u);return false;};
    const auto scale=[&](std::uint32_t factor,std::uint32_t site=0x39a779u) {
        publish_cutoff(c,fp,work,half_rate,factor,site);
        return true;
    };
    if(rate==44100 || (!version_one && rate>=44100)) {
        if(weighted_less(0x421390u))return scale(0x46a240u);
        return disable();
    }
    if(rate==22050 || (!version_one && rate>=22050)) {
        if(!weighted_less(0x421384u))return disable();
        return scale(weighted_less(0x46a214u)?0x42138cu:0x46a22cu);
    }
    if(rate==16000 || (!version_one && rate>=16000)) {
        if(compare_ratio(fp,f32(c.memory,0x46a0ccu),mono)&0x100u) {
            store(c.memory,c.observe,0x39a781u,work+0x3c8u,3u);
            return scale(0x46a0ccu,0x39a790u);
        }
        return scale(0x421394u);
    }
    if(rate==11025 || (!version_one && rate>=11025)) {
        publish_cutoff(c,fp,work,half_rate,0x46a22cu,0x39a68fu);
        if(!(mono_cmp(0x46a194u)&0x100u))store(c.memory,c.observe,0x39a6a9u,work+0x3c8u,3u);
        return true;
    }
    if(rate==8000 || (!version_one && rate>=8000)) {
        const auto low=mono_cmp(0x46a428u)&0x4100u;
        if(low==0x100u || low==0x4000u)return scale(0x46a0ccu,0x39a790u);
        const auto high=mono_cmp(0x46a13cu)&0x4100u;
        if(high!=0x100u && high!=0x4000u)return disable();
        return scale(0x46a138u);
    }
    if(!(mono_cmp(0x42135cu)&0x100u))return scale(0x46a13cu);
    if(mono_cmp(0x42138cu)&0x100u)return scale(0x46a0ccu,0x39a790u);
    return scale(0x42138cu);
}

inline bool allocate_quantizer(Call &c,std::uint32_t work) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto count=u16(c.memory,work+0x58u)*u32(c.memory,work+0x350u);
    const auto rows=u32(c.memory,work+0x90u);
    constexpr std::array slots{
        std::array{0x39a7abu,0x39a7b2u,0x3ccu},std::array{0x39a7c6u,0x39a7cdu,0x3d0u},
        std::array{0x39a7e4u,0x39a7ebu,0x3d8u},std::array{0x39a802u,0x39a809u,0x3dcu},
        std::array{0x39a820u,0x39a827u,0x3d4u}};
    const std::array sizes{rows*4u,count,count*4u,count*4u,count*4u};
    for(unsigned i=0;i<slots.size();++i) {
        const auto [invoke,site,offset]=slots[i];
        eax=sizes[i];
        c.push(invoke-1u,eax);
        pcm_workspace::allocate(c,invoke);
        compare_flags(c.abi,eax,0u);
        store(c.memory,c.observe,site,work+offset,eax);
        if(!eax)return false;
    }
    return true;
}

inline void version_one_cutoff(Call &c,Floating &fp,std::uint32_t work) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto counts=u32(c.memory,work+0x3acu);
    const auto active=u32(c.memory,work+0x3ccu);
    const auto count=signed_value(u32(c.memory,counts));
    if(count>std::int32_t(pcm_bands::critical_band_count))
        throw FormatError("PCM quantizer exceeds the original critical-band table");
    const auto cutoff=f32(c.memory,work+0x3bcu);
    for(;signed_value(ecx)<count;++ecx) {
        c.push(0x39a889u,ecx);
        const auto maximum=pcm_bands::truncate_band(c,fp.store_single(cutoff),0x39a88au,0x39a88du);
        edx=u16(c.memory,pcm_bands::critical_band_table+2u*ecx);
        if(signed_value(edx)>signed_value(maximum)) {
            store(c.memory,c.observe,0x39a8b1u,active,ecx);
            break;
        }
    }
    if(ecx==std::uint32_t(count))store(c.memory,c.observe,0x39a8c1u,work+0x30u,0u);
}

inline void version_two_cutoff(Call &c,Floating &fp,std::uint32_t work,float inverse_rate,std::uint32_t rows) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto counts=u32(c.memory,work+0x3acu),active=u32(c.memory,work+0x3ccu);
    const auto subdivisions=signed_value(u32(c.memory,work+0x90u));
    if(subdivisions>31)throw FormatError("PCM quantizer subdivision count exceeds transform limits");
    const auto cutoff=f32(c.memory,work+0x3bcu),midpoint=f32(c.memory,0x46a0ccu);
    for(;signed_value(ecx)<subdivisions;++ecx,rows+=pcm_bands::band_row_bytes) {
        const auto count=signed_value(u32(c.memory,counts+4u*ecx));
        const auto slot=active+4u*ecx;
        store(c.memory,c.observe,0x39a8e6u,slot,std::uint32_t(count)-1u);
        const auto window=std::uint32_t(signed_value(u32(c.memory,work+0x318u))/std::int32_t(1u<<ecx));
        c.push(0x39a8f5u,ecx);
        store(c.memory,c.observe,0x39a8f8u,ebp-4u,window);
        long double extended;
        asm volatile("fildl %1\n\tfmuls %2\n\tfmuls %3\n\tfadds %4\n\tfstpt %0"
            :"=m"(extended):"m"(window),"m"(inverse_rate),"m"(cutoff),"m"(midpoint):"st");
        const auto threshold=pcm_bands::truncate_band(c,fp.store_single(extended),0x39a90du,0x39a910u);
        for(edx=1u;signed_value(edx)<count;++edx) {
            if(signed_value(u32(c.memory,rows+4u*edx))>signed_value(threshold)) {
                store(c.memory,c.observe,0x39a940u,slot,--edx);
                break;
            }
        }
        store(c.memory,c.observe,0x39a943u,ebp+8u,rows+pcm_bands::band_row_bytes);
    }
}

inline void initialize_quantizer(M &memory,Abi &abi,FP control,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x39a5e7u,ebp);ebp=esp;
    c.push(0x39a5eau,ecx);c.push(0x39a5ebu,ecx);
    c.push(0x39a5f2u,ebx);c.push(0x39a5f3u,esi);
    esi=u32(memory,ebp+8u);eax=u32(memory,esi+0x54u);
    store(memory,observe,0x39a5fau,ebp+8u,eax);
    ebx=1u;c.push(0x39a603u,edi);edi=0;
    const bool version_one=u32(memory,esi+0x44u)==1u;
    bool enabled;
    {
        Floating fp(abi,control);
        const auto half_rate=pcm_bands::scale_integer(eax,f32(memory,0x46a0ccu),fp);
        store(memory,observe,0x39a60bu,esi+0x30u,1u);
        ecx=std::bit_cast<std::uint32_t>(half_rate);
        store(memory,observe,0x39a60eu,ebp+8u,ecx);
        store(memory,observe,0x39a614u,esi+0x3bcu,ecx);
        enabled=choose_cutoff(c,fp,esi,signed_value(eax),half_rate,version_one);
    }
    eax=0;
    if(enabled) {
        if(allocate_quantizer(c,esi)) {
            Floating fp(abi,control);
            const auto reciprocal=pcm_bands::reciprocal_rate(u32(memory,esi+0x54u),f32(memory,0x46a0d0u),fp);
            const auto rows=u32(memory,esi+0x3b0u);
            store(memory,observe,0x39a871u,ebp+8u,rows);
            store(memory,observe,0x39a874u,ebp-8u,std::bit_cast<std::uint32_t>(reciprocal));
            ecx=0;
            if(version_one)version_one_cutoff(c,fp,esi);
            else version_two_cutoff(c,fp,esi,reciprocal,rows);
            const auto active=u32(memory,esi+0x3ccu);
            store(memory,observe,0x39a958u,esi+0x3c0u,u32(memory,active));
            eax=0;
        } else eax=0x8007000eu;
    }
    if(!eax)logic_flags(abi,eax,4u);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_quantizer

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_quantizer_kernels() {
    static constexpr Kernel entries[]{
        {0x395635u,pcm_bands::build_bands,{0xf9u,0u,0xffu},false},
        {0x39a5e7u,pcm_quantizer::initialize_quantizer,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
