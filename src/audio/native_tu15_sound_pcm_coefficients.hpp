#pragma once

#include "audio/native_tu15_sound_pcm_coefficient_scale.hpp"

namespace halo2::native_tu15_sound::pcm_coefficients {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::signed_word;

inline void require_float_lanes(const Abi &abi,unsigned count) {
    if(abi.x87_depth+count>8u)throw FormatError("WMA coefficients exceed the original x87 stack extent");
}

inline void clear_coefficient_buffers(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,0u,2u);
    store(c.memory,c.observe,0x394ce6u,ebp+8u,0u);
    if(!channels)return;

    for(edx=0;edx<channels;) {
        edi=u32(c.memory,u32(c.memory,esi+0x3a0u)+edx*0x70u+0x30u);
        ecx=(u32(c.memory,esi+0x328u)<<2u)>>2u;
        eax=0;
        for(;ecx;--ecx,edi+=4u)store(c.memory,c.observe,0x394d0au,edi,0u);
        store(c.memory,c.observe,0x394d11u,ebp+8u,++edx);
        eax=channels;
    }
    edi=0;logic_flags(c.abi,edi,4u);
}

inline bool read_subframe_header(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x394cb7u,u32(c.memory,ebp+0xcu));c.push(0x394cbau,ebx);
    c.push(0x394cbbu,0x394cc0u);c.owner(0x394cbbu,0x399c72u,8u);
    compare_flags(c.abi,eax,0u);
    store(c.memory,c.observe,0x394cc2u,ebp-4u,eax);
    if(signed_word(eax)<0)return false;

    c.push(0x394ccbu,u32(c.memory,esi+0x344u));
    c.push(0x394cd1u,0x394cd6u);c.owner(0x394cd1u,0x3961b5u,4u);
    {
        Floating floating(c.abi,fp);
        const auto scalar=floating.pop();
        store(c.memory,c.observe,0x394cd6u,esi,std::bit_cast<std::uint32_t>(floating.store_single(scalar)));
    }
    const auto state=u32(c.memory,ebx+0x1cu);
    compare_flags(c.abi,state,6u);
    if(state!=6u)return false;
    clear_coefficient_buffers(c);
    ecx=u32(c.memory,ebx);
    store(c.memory,c.observe,0x394d26u,ebx+0x18u,1u);
    low16(eax,u16(c.memory,esi+0x324u)-1u);
    store16(c.memory,c.observe,0x394d36u,ecx+0x74u,eax);
    store16(c.memory,c.observe,0x394d3au,ebx+0x24u,0u);
    store(c.memory,c.observe,0x394d3eu,ebx+0x20u,0u);
    return true;
}

inline void align_v1_channel(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto version=u32(c.memory,esi+0x44u);
    compare_flags(c.abi,version,1u);
    if(version!=1u)return;
    ecx=u32(c.memory,ebx+0x54u)&7u;
    eax=u32(c.memory,ebp+0xcu);
    store(c.memory,c.observe,0x394d7bu,eax,u32(c.memory,eax)+ecx);
    eax=u32(c.memory,ebx+0x54u);ecx=eax&7u;eax-=ecx;
    store(c.memory,c.observe,0x394d87u,ebx+0x54u,eax);
}

inline bool unpack_channels(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    for(;;) {
        eax=s16(c.memory,ebx+0x24u);ecx=u16(c.memory,esi+0x58u);
        compare_flags(c.abi,eax,ecx);
        if(signed_word(eax)>=signed_word(ecx))break;
        eax=u32(c.memory,esi+0x3a0u)+eax*0x70u;
        const auto selected=u32(c.memory,eax+0x24u);
        compare_flags(c.abi,selected,0u);
        if(selected) {
            c.push(0x394d55u,u32(c.memory,ebp+0xcu));c.push(0x394d58u,eax);c.push(0x394d59u,ebx);
            c.push(0x394d5au,u32(c.memory,ebx));
            c.push(0x394d5cu,0x394d61u);c.owner(0x394d5cu,0x396260u,16u);
            compare_flags(c.abi,eax,0u);
            store(c.memory,c.observe,0x394d63u,ebp-4u,eax);
            if(signed_word(eax)<0)return false;
        }
        align_v1_channel(c);
        low16(eax,u16(c.memory,esi+0x324u)-1u);
        ecx=u32(c.memory,ebx);
        store16(c.memory,c.observe,0x394d95u,ecx+0x74u,eax);
        store16(c.memory,c.observe,0x394d99u,ebx+0x24u,u16(c.memory,ebx+0x24u)+1u);
    }
    store(c.memory,c.observe,0x394da9u,ebx+0x18u,2u);
    return true;
}

inline void stage_output_channels(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,0u,2u);
    store(c.memory,c.observe,0x394db4u,ebp+0xcu,0u);
    if(!channels)return;
    store(c.memory,c.observe,0x394db9u,ebp+8u,0u);
    for(unsigned i=0;i<channels;++i) {
        edx=u32(c.memory,esi+0x3a0u)+i*0x70u;
        const auto selected=u32(c.memory,edx+0x24u);
        compare_flags(c.abi,selected,0u);
        if(selected) {
            store(c.memory,c.observe,0x394dcau,edx+0x28u,0u);
            const auto stage=u32(c.memory,esi+0x48u);
            compare_flags(c.abi,stage,3u);
            if(stage==3u) {
                c.push(0x394dd3u,3u);c.push(0x394dd5u,edx);
                c.push(0x394dd6u,u32(c.memory,esi+0x60u));c.push(0x394dd9u,u32(c.memory,edx+0x30u));
                c.push(0x394ddcu,0x394de1u);c.owner(0x394ddcu,0x396637u,16u);
            }
        } else {
            ebx=u32(c.memory,esi+0x60u)<<2u;
            edi=u32(c.memory,edx+0x60u);
            for(ecx=ebx>>2u;ecx;--ecx,edi+=4u)store(c.memory,c.observe,0x394df3u,edi,0u);
            eax=edi=0;
            store(c.memory,c.observe,0x394dfcu,edx+0x28u,0u);
        }
        eax=channels;
        store(c.memory,c.observe,0x394e06u,ebp+0xcu,i+1u);
        store(c.memory,c.observe,0x394e09u,ebp+8u,(i+1u)*0x70u);
        compare_flags(c.abi,i+1u,eax);
    }
}

inline void combine_stereo(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,2u,2u);
    if(channels!=2u)return;
    const auto mode=u32(c.memory,esi+0x338u);
    compare_flags(c.abi,mode,1u);
    if(mode!=1u)return;
    eax=u32(c.memory,esi+0x3a0u);
    if(!u32(c.memory,eax+0x24u) && !u32(c.memory,eax+0x94u))return;
    edx=u32(c.memory,esi+0x328u);ecx=u32(c.memory,eax+0x30u);eax=u32(c.memory,eax+0xa0u);
    if(signed_word(edx)>0) {
        require_float_lanes(c.abi,3u);
        Floating floating(c.abi,fp);
        for(;edx;--edx,ecx+=4u,eax+=4u) {
            const auto mid=f32(c.memory,ecx),side=f32(c.memory,eax);
            float left,right;
            asm volatile("flds %2; flds %3; fld %%st(0); fadd %%st(2),%%st; fstps %0;"
                "fld %%st(1); fsub %%st(1),%%st; fstps %1; fstp %%st(0); fstp %%st(0)"
                :"=&m"(left),"=&m"(right):"m"(mid),"m"(side):"st","st(1)","st(2)");
            store(c.memory,c.observe,0x394e50u,ecx,std::bit_cast<std::uint32_t>(left));
            store(c.memory,c.observe,0x394e59u,eax,std::bit_cast<std::uint32_t>(right));
        }
        floating.clear_c1();
    }
    ecx=u32(c.memory,esi+0x3a0u);eax=1u;
    store(c.memory,c.observe,0x394e6eu,ecx+0x24u,eax);
    ecx=u32(c.memory,esi+0x3a0u);
    store(c.memory,c.observe,0x394e77u,ecx+0x94u,eax);
}

inline void save_transform_gain(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto version=u32(c.memory,esi+0x44u);
    compare_flags(c.abi,version,1u);
    if(version==1u) {
        eax=u32(c.memory,esi+0x34cu);store(c.memory,c.observe,0x394e89u,ebp+8u,eax);
    } else {
        require_float_lanes(c.abi,1u);
        Floating floating(c.abi,fp);
        const auto length=signed_word(u32(c.memory,esi+0x60u));
        const auto full=f32(c.memory,0x46a11cu);
        float scale;std::uint16_t fp_status;
        asm volatile("fildl %2; fdivrs %3; fstps %0; fnstsw %1"
            :"=m"(scale),"=m"(fp_status):"m"(length),"m"(full):"st");
        c.abi.x87_status=std::uint16_t((c.abi.x87_status&~0x200u)|(fp_status&0x200u));
        store(c.memory,c.observe,0x394e97u,ebp+8u,std::bit_cast<std::uint32_t>(scale));
    }
}

inline void transform_channel(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    {
        require_float_lanes(c.abi,1u);
        Floating floating(c.abi,fp);
        const auto scale=f32(c.memory,ebp+8u);
        floating.push(scale);
        c.push(0x394eb4u,0u);c.push(0x394eb6u,ecx);
        const auto value=floating.pop();
        store(c.memory,c.observe,0x394eb7u,esp,std::bit_cast<std::uint32_t>(floating.store_single(value)));
    }
    c.push(0x394ebau,u32(c.memory,ebx+0x60u));c.push(0x394ebdu,esi);
    c.push(0x394ebeu,0x394ec4u);c.owner(0x394ebeu,u32(c.memory,esi+0x3fcu),16u);
}

inline void publish_coefficients(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    stage_output_channels(c);
    combine_stereo(c,fp);
    save_transform_gain(c,fp);
    const auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,0u,2u);
    store(c.memory,c.observe,0x394e9eu,ebp+0xcu,0u);
    for(unsigned i=0;i<channels;++i,edi+=0x70u) {
        ebx=u32(c.memory,esi+0x3a0u)+edi;
        const auto selected=u32(c.memory,ebx+0x24u);
        compare_flags(c.abi,selected,0u);
        if(selected)transform_channel(c,fp);
        constexpr std::array sites{0x394ecdu,0x394ed6u,0x394edfu,0x394ee8u,0x394ef1u};
        eax=u32(c.memory,esi+0x358u);
        store(c.memory,c.observe,0x394ecau,ebp+0xcu,i+1u);
        for(unsigned j=0;j<sites.size();++j) {
            eax=u32(c.memory,esi+0x358u+j*4u);
            store(c.memory,c.observe,sites[j],ebx+0x4cu+j*4u,eax);
        }
        eax=channels;compare_flags(c.abi,i+1u,eax);
    }
}

// 394C8C advances the configured coefficient path and dispatches the
// bitstream unpack and sample transform via their original owners.
inline void decode_coefficients(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x394c8cu,ebp);ebp=esp;c.push(0x394c8fu,ecx);c.push(0x394c90u,ebx);
    ebx=u32(memory,ebp+8u);const auto phase=u32(memory,ebx+0x18u);
    c.push(0x394c97u,esi);esi=u32(memory,ebx);c.push(0x394c9au,edi);edi=0;
    Flags flags;eax=flags.minus(phase,0u,4u);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    store(memory,observe,0x394c9fu,ebp-4u,0u);
    for(unsigned i=0;i<std::min(phase,2u);++i)eax=flags.increment(eax,4u,true);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    if(phase<=2u && (phase || read_subframe_header(c,fp)) && (phase==2u || unpack_channels(c)))
        publish_coefficients(c,fp);
    eax=u32(memory,ebp-4u);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_coefficients

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_coefficients_kernels() {
    static constexpr Kernel entries[]{
        {0x394c8cu,pcm_coefficients::decode_coefficients,{0xf9u,0u,0xffu},true},
        {0x3961b5u,pcm_coefficient_scale::gain,{0xf9u,0u,0xffu},true},
        {0x396637u,source_eligibility::run<pcm_coefficient_scale::detect_nonzero_channel>},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
