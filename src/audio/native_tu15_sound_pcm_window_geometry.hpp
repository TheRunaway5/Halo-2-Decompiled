#pragma once

#include "audio/native_tu15_sound_pcm_subframe_state.hpp"

namespace halo2::native_tu15_sound::pcm_subframe {

inline std::uint32_t half_with_sign(std::uint32_t value,std::uint32_t &sign) {
    sign=signed_word(value)<0?0xffffffffu:0u;
    return std::uint32_t(signed_word(value)/2);
}

inline std::uint32_t signed_quotient(std::uint32_t numerator,std::uint32_t denominator,std::uint32_t &remainder) {
    const auto dividend=std::int64_t(signed_word(numerator)),divisor=std::int64_t(signed_word(denominator));
    if(!divisor || (dividend==INT32_MIN && divisor==-1))
        throw FormatError("WMA subframe geometry has invalid size division");
    remainder=std::uint32_t(dividend%divisor);
    return std::uint32_t(dividend/divisor);
}

struct WindowBank {std::uint32_t samples,slot,bytes;};
inline constexpr std::array<WindowBank,6> windows{{
    {64u,0x424u,0x100u},{128u,0x420u,0x200u},{256u,0x41cu,0x400u},
    {512u,0x418u,0x800u},{1024u,0x414u,0x1000u},{2048u,0x410u,0x2000u},
}};

inline const WindowBank *find_window(Abi &abi,std::uint32_t size,std::uint32_t &remainder) {
    Flags flags;
    auto previous=0u;
    remainder=size;
    for(const auto &table:windows) {
        remainder=flags.minus(remainder,table.samples-previous,4u);
        abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
        if(!remainder)return &table;
        previous=table.samples;
    }
    return nullptr;
}

inline std::uint32_t scaled_window_operand(const M &memory,std::uint32_t table) {
    const auto step=f32(memory,table+0x20u),twice=f32(memory,0x46a11cu);
    float result;
    asm volatile("flds %1; fmuls %2; fstps %0":"=m"(result):"m"(step),"m"(twice):"st");
    return std::bit_cast<std::uint32_t>(result);
}

// 33C2B5 publishes the two window pointers and the associated transform
// operands for the shorter adjacent windows on each side of a subframe.
inline void select_window_operands(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    eax=u32(memory,esp+4u);ecx=u32(memory,eax+0x380u);
    c.push(0x33c2bfu,ebx);c.push(0x33c2c0u,esi);esi=u32(memory,eax+0x384u);c.push(0x33c2c9u,edi);
    ecx=std::uint32_t(std::min(signed_word(ecx),signed_word(esi)));
    const auto *before=find_window(abi,ecx,edx);
    std::uint32_t status=skip_packet;
    if(before) {
        store(memory,observe,0x33c334u,eax+0x428u,u32(memory,eax+before->slot));
        const auto table=u32(memory,0x3a52e0u+(ecx>>7u)*4u);
        const auto sine=u32(memory,table),cosine=u32(memory,table+4u);
        store(memory,observe,0x33c346u,eax+0x358u,sine);
        store(memory,observe,0x33c34fu,eax+0x35cu,cosine);
        store(memory,observe,0x33c359u,eax+0x360u,sine^0x80000000u);
        store(memory,observe,0x33c368u,eax+0x364u,cosine);
        if(abi.x87_depth>6u)throw FormatError("WMA window setup exceeds the original x87 stack extent");
        Floating floating(abi,fp);
        store(memory,observe,0x33c37du,eax+0x368u,scaled_window_operand(memory,table));
        edx=std::uint32_t(std::min(signed_word(u32(memory,eax+0x388u)),signed_word(esi)));
        const auto *after=find_window(abi,edx,ecx);
        if(after) {
            store(memory,observe,0x33c3ffu,eax+0x42cu,u32(memory,eax+after->slot)+after->bytes);
            ecx=u32(memory,0x3a52e0u+(edx>>7u)*4u);
            const auto next_cosine=u32(memory,ecx+4u);
            edx=u32(memory,ecx);
            store(memory,observe,0x33c412u,eax+0x36cu,next_cosine);
            store(memory,observe,0x33c41cu,eax+0x370u,edx^0x80000000u);
            store(memory,observe,0x33c425u,eax+0x374u,next_cosine);
            store(memory,observe,0x33c42du,eax+0x378u,edx);
            store(memory,observe,0x33c438u,eax+0x37cu,scaled_window_operand(memory,ecx));
            status=0;logic_flags(abi,status,4u);
        }
        floating.clear_c1();
    }
    eax=status;edi=c.pop();esi=c.pop();ebx=c.pop();pop_return(memory,abi,4u);
}

inline bool select_band_layout(Call &c,std::uint32_t length) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const bool split=signed_word(u32(c.memory,esi+0x174u))>1;
    ecx=0;
    if(split) {
        const auto ratio=signed_quotient(u32(c.memory,esi+0x31cu),length,edx);
        if(ratio>1u) {
            ecx=std::bit_width(ratio)-1u;
            edx=1u;
        }
        const auto available=u32(c.memory,esi+0x90u);
        compare_flags(c.abi,ecx,available);
        store(c.memory,c.observe,0x395f2fu,esi+0x94u,ecx);
        if(signed_word(ecx)>=signed_word(available)) {
            store(c.memory,c.observe,0x395f37u,ebp-4u,skip_packet);
            return false;
        }
    } else store(c.memory,c.observe,0x395f69u,esi+0x94u,0u);
    eax=u32(c.memory,u32(c.memory,esi+0x3acu)+ecx*4u);
    const auto layout=u32(c.memory,esi+0x3b0u)+ecx*0x68u;
    store(c.memory,c.observe,split?0x395f55u:0x395f71u,esi+0x350u,eax);
    store(c.memory,c.observe,split?0x395f5bu:0x395f7du,esi+0x354u,layout);
    return true;
}

inline void stage_window_sizes(Call &c,std::uint32_t length) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto full=u32(c.memory,esi+0x31cu);
    const auto first=signed_quotient(u32(c.memory,esi+0x32cu)*length,full,edx);
    const auto last=signed_quotient(u32(c.memory,esi+0x330u)*length,full,edx);
    store(c.memory,c.observe,0x395f95u,esi+0x324u,first);
    store(c.memory,c.observe,0x395fa7u,esi+0x328u,last);
    edi=length;store(c.memory,c.observe,0x395fbeu,esi+0x98u,length*2u);
    store(c.memory,c.observe,0x395fcbu,esi+0xa0u,half_with_sign(length,edx));
    store(c.memory,c.observe,0x395fd3u,esi+0x60u,length);
    eax=u32(c.memory,esi+0x3a0u);
    store(c.memory,c.observe,0x395fdcu,esi+0x9cu,length);
    store(c.memory,c.observe,0x395fe2u,eax+0x20u,last-first);
    edx=u32(c.memory,esi+0x3a4u);ecx=edx+(full-length)*4u;
    store(c.memory,c.observe,0x395ffau,eax+0x30u,ecx);
    store(c.memory,c.observe,0x395ffdu,eax+0x60u,ecx);
    if(u16(c.memory,esi+0x58u)==2u) {
        eax+=0x70u;
        store(c.memory,c.observe,0x396013u,eax+0x20u,last-first);
        ecx=edx+(full*2u-length)*4u;
        store(c.memory,c.observe,0x39602du,eax+0x30u,ecx);
        store(c.memory,c.observe,0x396030u,eax+0x60u,ecx);
    }
}

inline void stage_band_quantizer(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto mode=u32(c.memory,esi+0x30u);compare_flags(c.abi,mode,1u);
    if(mode!=1u)return;
    {
        if(c.abi.x87_depth>6u)throw FormatError("WMA band setup exceeds the original x87 stack extent");
        Floating floating(c.abi,fp);
        const auto length=signed_word(u32(c.memory,esi+0x98u)),rate=signed_word(u32(c.memory,esi+0x54u));
        const auto base=f32(c.memory,esi+0x3bcu),rounding=f32(c.memory,0x46a0ccu);
        float value;std::uint16_t status;
        c.push(0x39603fu,ecx);
        asm volatile("fildl %2; fmuls %3; fildl %4; .byte 0xde,0xf9; fadds %5; fstps %0; fnstsw %1"
            :"=m"(value),"=m"(status):"m"(length),"m"(base),"m"(rate),"m"(rounding):"st","st(1)");
        c.abi.x87_status=std::uint16_t((c.abi.x87_status&~0x200u)|(status&0x200u));
        store(c.memory,c.observe,0x396051u,esp,std::bit_cast<std::uint32_t>(value));
    }
    // 39A282 uses a plain RET. The original caller leaves its argument
    // on the stack, including through the saved-register pops.
    c.push(0x396054u,0x396059u);c.owner(0x396054u,0x39a282u,0u);
    edx=u32(c.memory,esi+0x60u);ecx=esi+0x3c4u;
    store(c.memory,c.observe,0x396064u,ecx,eax);
    if(signed_word(eax)>signed_word(edx))store(c.memory,c.observe,0x396068u,ecx,edx);
    ecx=u32(c.memory,esi+0x3ccu);eax=u32(c.memory,ecx+u32(c.memory,esi+0x94u)*4u);
    store(c.memory,c.observe,0x396079u,esi+0x3c0u,eax);
}

inline void stage_overlap_bounds(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,esi+0x70u);
    const auto active=eax;
    if(signed_word(active)>0)ebx=u32(c.memory,esi+active*4u+0x174u);
    else ebx=u32(c.memory,esi+0xa4u+u32(c.memory,esi+0xa4u)*4u);
    ecx=u32(c.memory,esi+0x174u)-1u;
    store(c.memory,c.observe,0x3960a5u,esi+0x380u,ebx);
    edi=signed_word(active)<signed_word(ecx)?u32(c.memory,esi+active*4u+0x17cu):u32(c.memory,esi+0x248u);
    ecx=u32(c.memory,esi+0x384u);
    store(c.memory,c.observe,0x3960c4u,esi+0x388u,edi);
    if(signed_word(ebx)>=signed_word(ecx)) {
        store(c.memory,c.observe,0x3960ccu,esi+0x38cu,0u);
        store(c.memory,c.observe,0x3960d3u,esi+0x390u,ecx);
    } else {
        eax=half_with_sign(ecx-ebx,edx);store(c.memory,c.observe,0x3960e4u,esi+0x38cu,eax);
        eax=half_with_sign(ecx+ebx,edx);store(c.memory,c.observe,0x3960f2u,esi+0x390u,eax);
    }
    const auto length=u32(c.memory,esi+0x9cu);
    if(signed_word(edi)>=signed_word(ecx)) {
        compare_flags(c.abi,edi,ecx);
        store(c.memory,c.observe,0x396102u,esi+0x394u,length);
        eax=u32(c.memory,esi+0x98u);
    } else {
        eax=half_with_sign(ecx-edi,edx)+length;store(c.memory,c.observe,0x39611fu,esi+0x394u,eax);
        const auto half=half_with_sign(ecx+edi,edx);
        Flags flags;eax=flags.plus(half,length,4u);c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    }
    c.push(0x396133u,esi);store(c.memory,c.observe,0x396134u,esi+0x398u,eax);
    c.push(0x39613au,0x39613fu);c.owner(0x39613au,0x33c2b5u,4u);
}

// 395EDE prepares dimensions, channel coefficient buffers and overlap
// boundaries for the currently selected subframe.
inline void stage_window_geometry(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x395edeu,ebp);ebp=esp;c.push(0x395ee1u,ecx);c.push(0x395ee2u,ebx);c.push(0x395ee3u,esi);
    esi=u32(memory,ebp+8u);eax=u32(memory,esi+0x70u);c.push(0x395eeau,edi);
    edi=esi+eax*4u+0x178u;const auto length=u32(memory,edi);ebx=length;
    store(memory,observe,0x395efdu,ebp-4u,0u);
    store(memory,observe,0x395f00u,esi+0x384u,length);
    if(select_band_layout(c,length)) {
        stage_window_sizes(c,length);
        stage_band_quantizer(c,fp);
        stage_overlap_bounds(c);
    }
    eax=u32(memory,ebp-4u);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,4u);
}

inline void truncate_band_extent(M &m,Abi &abi,FP fp,const O &,const Services &) {
    const auto value=f32(m,abi.gp[4]+4u);
    FpScope scope(abi.floating_point.value_or(fp));
    abi.gp[0]=std::uint32_t(_mm_cvttss_si32(_mm_set_ss(value)));
    abi.floating_point=FP{abi.floating_point.value_or(fp).x87_control_word,_mm_getcsr()};
    pop_return(m,abi);
}
} // namespace halo2::native_tu15_sound::pcm_subframe

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_window_geometry_kernels() {
    using namespace pcm_subframe;
    static constexpr Kernel entries[]{
        {0x395edeu,stage_window_geometry,{0xf9u,0u,0xffu},true},
        {0x33c2b5u,select_window_operands},
        {0x39a282u,truncate_band_extent},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
