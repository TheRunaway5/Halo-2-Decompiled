#pragma once

#include "audio/native_tu15_sound_pcm_decoder.hpp"

namespace halo2::native_tu15_sound::pcm_bands {
using source_eligibility::Call;
using source_eligibility::compare_flags;

constexpr std::uint32_t critical_band_table=0x3a575cu;
constexpr unsigned critical_band_count=25u,band_row_bytes=0x68u;

inline std::int32_t signed_value(std::uint32_t bits) {return std::bit_cast<std::int32_t>(bits);}

inline float reciprocal_rate(std::uint32_t rate,float one,Floating &fp) {
    long double result;
    asm volatile("fildl %1\n\tfdivrs %2\n\tfstpt %0":"=m"(result):"m"(rate),"m"(one):"st");
    return fp.store_single(result);
}

inline float scale_integer(std::uint32_t value,float factor,Floating &fp) {
    long double result;
    asm volatile("fildl %1\n\tfmuls %2\n\tfstpt %0":"=m"(result):"m"(value),"m"(factor):"st");
    return fp.store_single(result);
}

// 39A282 uses CVTTSS2SI regardless of MXCSR's rounding mode. Preserve its
// precision and invalid exceptions along with the preceding x87 spill.
inline std::uint32_t truncate_band(Call &c,float value,std::uint32_t site,std::uint32_t return_site) {
    store(c.memory,c.observe,site,c.abi.gp[4],std::bit_cast<std::uint32_t>(value));
    c.push(return_site,return_site+5u);
    std::uint32_t result;
    asm volatile("cvttss2si %1,%0":"=r"(result):"m"(value));
    c.abi.gp[0]=result;
    pop_return(c.memory,c.abi,4u);
    return result;
}

struct BandEdge {std::uint32_t instruction,offset,value;};
struct BandPreset {std::uint32_t count_site=0;std::span<const BandEdge> edges{};};

// Original initial values and store order, before quarter-bin rounding.
inline BandPreset band_preset(std::int32_t rate,std::int32_t window) {
    static constexpr BandEdge high_long[]{
        {0x39571cu,0x4u,0x5u},{0x395722u,0x8u,0xcu},{0x395729u,0xcu,0x12u},
        {0x395730u,0x10u,0x19u},{0x395737u,0x14u,0x22u},{0x39573eu,0x18u,0x2eu},
        {0x395745u,0x1cu,0x36u},{0x39574cu,0x20u,0x3fu},{0x395753u,0x24u,0x56u},
        {0x39575au,0x28u,0x66u},{0x395761u,0x2cu,0x7bu},{0x395768u,0x30u,0x95u},
        {0x39576fu,0x34u,0xb3u},{0x395776u,0x38u,0xddu},{0x39577du,0x3cu,0x117u},
        {0x395784u,0x40u,0x168u},{0x39578bu,0x44u,0x200u},
    };
    static constexpr BandEdge high_middle[]{
        {0x395813u,0x8u,0xbu},{0x39581au,0xcu,0x11u},{0x395821u,0x10u,0x17u},
        {0x395828u,0x14u,0x1fu},{0x39582fu,0x1cu,0x2bu},{0x395836u,0x20u,0x33u},
        {0x39583du,0x24u,0x3eu},{0x395844u,0x28u,0x4au},{0x39584bu,0x2cu,0x59u},
        {0x395852u,0x30u,0x6eu},{0x395859u,0x34u,0x8bu},{0x395860u,0x38u,0xb4u},
        {0x3959dbu,0x4u,0x5u},{0x3959e1u,0x18u,0x25u},{0x3959e8u,0x3cu,0x100u},
    };
    static constexpr BandEdge high_short[]{
        {0x395886u,0x4u,0x4u},{0x39588cu,0x8u,0x9u},{0x395893u,0xcu,0xcu},
        {0x395896u,0x10u,0x10u},{0x39589du,0x14u,0x15u},{0x3958a4u,0x18u,0x1au},
        {0x3958abu,0x1cu,0x25u},{0x3958b2u,0x20u,0x2du},{0x3958b9u,0x24u,0x37u},
        {0x3958c0u,0x28u,0x46u},{0x3958c7u,0x2cu,0x5au},{0x3958ceu,0x30u,0x80u},
    };
    static constexpr BandEdge medium_long[]{
        {0x395901u,0x4u,0x6u},{0x395907u,0x8u,0xdu},{0x39590eu,0xcu,0x14u},
        {0x395915u,0x10u,0x1du},{0x39591cu,0x14u,0x29u},{0x395923u,0x18u,0x37u},
        {0x39592au,0x1cu,0x4au},{0x395931u,0x20u,0x65u},{0x395938u,0x24u,0x8du},
        {0x39593fu,0x28u,0xaau},{0x395946u,0x2cu,0xcdu},{0x39594du,0x30u,0xf6u},
        {0x395954u,0x34u,0x130u},{0x39595bu,0x38u,0x180u},{0x395962u,0x3cu,0x1f0u},
        {0x395969u,0x40u,0x200u},
    };
    static constexpr BandEdge medium_middle[]{
        {0x395988u,0x8u,0xau},{0x39598fu,0xcu,0xfu},{0x395992u,0x10u,0x14u},
        {0x395999u,0x14u,0x1cu},{0x3959a0u,0x1cu,0x32u},{0x3959a7u,0x20u,0x46u},
        {0x3959aeu,0x24u,0x55u},{0x3959b5u,0x28u,0x66u},{0x3959bcu,0x2cu,0x7bu},
        {0x3959c3u,0x30u,0x98u},{0x3959cau,0x34u,0xc0u},{0x3959d1u,0x38u,0xf8u},
        {0x3959dbu,0x4u,0x5u},{0x3959e1u,0x18u,0x25u},{0x3959e8u,0x3cu,0x100u},
    };
    static constexpr BandEdge medium_short[]{
        {0x395a0fu,0x4u,0x4u},{0x395a15u,0x8u,0x9u},{0x395a1cu,0xcu,0xeu},
        {0x395a23u,0x10u,0x13u},{0x395a2au,0x14u,0x19u},{0x395a31u,0x18u,0x23u},
        {0x395a38u,0x1cu,0x33u},{0x395a3fu,0x20u,0x4cu},{0x395a46u,0x24u,0x60u},
        {0x395a4du,0x28u,0x7cu},{0x395a54u,0x2cu,0x80u},
    };
    static constexpr BandEdge low_middle[]{
        {0x395a83u,0x4u,0x5u},{0x395a89u,0x8u,0xcu},{0x395a90u,0xcu,0x12u},
        {0x395a97u,0x10u,0x19u},{0x395a9eu,0x14u,0x22u},{0x395aa5u,0x18u,0x2eu},
        {0x395aacu,0x1cu,0x3fu},{0x395ab3u,0x20u,0x56u},{0x395abau,0x24u,0x66u},
        {0x395ac1u,0x28u,0x7bu},{0x395ac8u,0x2cu,0x95u},{0x395acfu,0x30u,0xb3u},
        {0x395ad6u,0x34u,0xddu},{0x395addu,0x38u,0x100u},
    };
    static constexpr BandEdge low_short[]{
        {0x395b00u,0x4u,0x5u},{0x395b06u,0x8u,0xbu},{0x395b0du,0xcu,0x11u},
        {0x395b14u,0x10u,0x17u},{0x395b1bu,0x14u,0x1fu},{0x395b22u,0x18u,0x2bu},
        {0x395b29u,0x1cu,0x3eu},{0x395b30u,0x20u,0x59u},{0x395b37u,0x24u,0x6eu},
        {0x395b3eu,0x28u,0x80u},
    };
    if(rate>=44100) {
        switch(window) {
        case 1024:return {0x395712u,high_long};
        case 512:return {0x39580cu,high_middle};
        case 256:return {0x395880u,high_short};
        }
    } else if(rate>=32000) {
        switch(window) {
        case 1024:return {0x3958f7u,medium_long};
        case 512:return {0x395985u,medium_middle};
        case 256:return {0x395a05u,medium_short};
        }
    } else if(rate>=22050) {
        if(window==512)return {0x395a79u,low_middle};
        if(window==256)return {0x395af6u,low_short};
    }
    return {};
}

inline void version_one_bands(Call &c,Floating &fp,float inverse_rate,std::uint32_t work,std::uint32_t row) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto span=u32(c.memory,work+0x318u);
    const auto half=signed_value(span)/2;
    const auto midpoint=f32(c.memory,0x46a0ccu);
    store(c.memory,c.observe,0x39565eu,row,0u);
    store(c.memory,c.observe,0x395666u,ebp+8u,row+4u);
    for(ecx=0;ecx<critical_band_count;) {
        const auto site=row+4u*(ecx+1u);
        const auto frequency=u16(c.memory,critical_band_table+2u*ecx);
        const auto product=frequency*span;
        store(c.memory,c.observe,0x395674u,ebp-8u,product);
        c.push(0x395677u,ecx);
        long double extended;
        asm volatile("fildl %1\n\tfmuls %2\n\tfadds %3\n\tfstpt %0"
            :"=m"(extended):"m"(product),"m"(inverse_rate),"m"(midpoint):"st");
        const auto value=truncate_band(c,fp.store_single(extended),0x395684u,0x395687u);
        store(c.memory,c.observe,0x39568fu,site,value);
        store(c.memory,c.observe,0x395697u,ebp-8u,value);
        edx=signed_value(span)<0?0xffffffffu:0u;
        if(signed_value(value)>half) {
            store(c.memory,c.observe,0x3956c0u,site,std::uint32_t(half));
            Flags flags;flags.cf=bool(span&1u);
            ecx=flags.increment(ecx,4u,false);
            c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
            store(c.memory,c.observe,0x3956cbu,u32(c.memory,work+0x3acu),ecx);
            return;
        }
        store(c.memory,c.observe,0x3956a6u,ebp+8u,site+4u);
        ++ecx;compare_flags(c.abi,ecx,critical_band_count);
    }
}

inline void calculated_bands(Call &c,Floating &fp,float inverse_rate,std::uint32_t row,
    std::uint32_t counts,std::int32_t window) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto coefficient=scale_integer(std::uint32_t(window),inverse_rate,fp);
    const auto midpoint=f32(c.memory,0x46a11cu),quarter=f32(c.memory,0x46a130u);
    const auto half=window/2;
    store(c.memory,c.observe,0x395b4du,ebp-8u,1u);
    store(c.memory,c.observe,0x395b54u,ebp+8u,critical_band_table);
    store(c.memory,c.observe,0x395b60u,ebp-0x14u,std::bit_cast<std::uint32_t>(coefficient));
    unsigned count=0;
    std::int32_t last=0;
    for(unsigned i=0;i<critical_band_count && last<=half;++i) {
        const auto hz=u16(c.memory,critical_band_table+2u*i);
        store(c.memory,c.observe,0x395b69u,ebp-0x10u,hz);
        c.push(0x395b6cu,ecx);
        long double extended;
        asm volatile("fildl %1\n\tfmuls %2\n\tfadds %3\n\tfmuls %4\n\tfstpt %0"
            :"=m"(extended):"m"(hz),"m"(coefficient),"m"(midpoint),"m"(quarter):"st");
        const auto edge=truncate_band(c,fp.store_single(extended),0x395b7fu,0x395b82u)*4u;
        store(c.memory,c.observe,0x395b87u,ebp+8u,critical_band_table+2u*(i+1u));
        if(signed_value(edge)>last) {
            last=signed_value(edge);
            ++count;
            store(c.memory,c.observe,0x395b92u,ebp-8u,count+1u);
            store(c.memory,c.observe,0x395b95u,row+4u*count,edge);
        }
    }
    store(c.memory,c.observe,0x395bbdu,row+4u*count,std::uint32_t(half));
    edx=counts;
    store(c.memory,c.observe,0x395bc8u,counts+4u*ecx,count);
}

inline void configured_bands(Call &c,std::uint32_t row,std::uint32_t counts,const BandPreset &preset) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto count=std::uint32_t(preset.edges.size());
    store(c.memory,c.observe,preset.count_site,counts+4u*ecx,count);
    for(const auto [site,offset,value]:preset.edges)store(c.memory,c.observe,site,row+offset,value);
    store(c.memory,c.observe,0x395798u,ebp-8u,0u);
    store(c.memory,c.observe,0x3957a2u,ebp+8u,row+4u);
    for(edx=0;edx<count;) {
        const auto address=row+4u*(edx+1u);
        const auto rounded=(signed_value(u32(c.memory,address))+2)/4*4;
        store(c.memory,c.observe,0x3957b5u,ebp+8u,address+4u);
        store(c.memory,c.observe,0x3957bbu,ebp-8u,++edx);
        store(c.memory,c.observe,0x3957beu,address,std::uint32_t(rounded));
    }
}

inline void build_bands(M &memory,Abi &abi,FP control,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    Floating fp(abi,control);
    c.push(0x395635u,ebp);ebp=esp;esp-=0x14u;
    c.push(0x39563bu,ebx);c.push(0x39563cu,esi);c.push(0x39563du,edi);
    edi=u32(memory,ebp+8u);esi=u32(memory,edi+0x3b0u);ecx=0;
    const auto rate=u32(memory,edi+0x54u),version=u32(memory,edi+0x44u);
    const auto inverse_rate=reciprocal_rate(rate,f32(memory,0x46a0d0u),fp);
    store(memory,observe,0x395656u,ebp-0xcu,std::bit_cast<std::uint32_t>(inverse_rate));
    const auto counts=u32(memory,edi+0x3acu);
    compare_flags(abi,version,1u);
    if(version==1u)version_one_bands(c,fp,inverse_rate,edi,esi);
    else {
        const auto subdivisions=signed_value(u32(memory,edi+0x90u));
        if(subdivisions>31)throw FormatError("PCM frequency-band subdivision count exceeds transform limits");
        compare_flags(abi,std::uint32_t(subdivisions),0u);
        for(;signed_value(ecx)<subdivisions;esi+=band_row_bytes) {
            store(memory,observe,0x3956deu,esi,0u);
            const auto window=signed_value(u32(memory,edi+0x318u))/std::int32_t(1u<<ecx);
            store(memory,observe,0x3956f8u,ebp-4u,std::uint32_t(window));
            const auto preset=band_preset(signed_value(rate),window);
            if(preset.count_site)configured_bands(c,esi,counts,preset);
            else calculated_bands(c,fp,inverse_rate,esi,counts,window);
            ++ecx;compare_flags(abi,ecx,std::uint32_t(subdivisions));
        }
    }
    store(memory,observe,0x3957e4u,edi+0x354u,u32(memory,edi+0x3b0u));
    eax=u32(memory,counts);
    store(memory,observe,0x3957f2u,edi+0x350u,eax);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_bands
