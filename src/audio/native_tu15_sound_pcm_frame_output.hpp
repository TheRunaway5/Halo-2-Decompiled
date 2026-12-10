#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_frame_output {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::signed_word;

// 396520 selects the staged overlap size for the first output frame. The
// shorter overlap is used only when every channel meets both conditions.
inline void select_initial_overlap(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,esp+4u);c.push(0x396524u,ebx);ebx=1u;c.push(0x39652fu,esi);
    ebx=unsigned(u32(c.memory,eax+0x204u)!=0u);
    esi=u16(c.memory,eax+0x58u);
    if(esi) {
        const auto channels=u32(c.memory,eax+0x3a0u);
        ecx=channels+0x24u;
        for(edx=esi;edx;--edx,ecx+=0x70u)
            if(!u32(c.memory,ecx))ebx=0;
        if(ebx) {
            ecx=channels+0x28u;
            for(edx=esi;edx;--edx,ecx+=0x70u)
                if(u32(c.memory,ecx))ebx=0;
        }
    }
    store(c.memory,c.observe,0x396578u,eax+0x4cu,0u);
    esi=c.pop();logic_flags(c.abi,ebx,4u);
    const bool shorter=ebx!=0u;ebx=c.pop();
    ecx=u32(c.memory,eax+(shorter?0x318u:0x9cu));
    if(!shorter)store(c.memory,c.observe,0x396590u,eax+0x4cu,1u);
    store(c.memory,c.observe,0x396597u,eax+0x3b8u,ecx);
    pop_return(c.memory,c.abi,4u);
}

inline void reset_frame_channels(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto channels=u16(c.memory,esi+0x58u);
    const auto midpoint=signed_word(u32(c.memory,esi+0x60u))/2;
    for(unsigned i=0;i<channels;++i) {
        ecx=u32(c.memory,esi+0x3a0u)+i*0x70u;edx=u32(c.memory,ecx+0x60u);
        store(c.memory,c.observe,0x396882u,ecx+0x3cu,edx+std::uint32_t(midpoint)*4u);
        store16(c.memory,c.observe,0x396889u,ecx+0x38u,0u);
        store(c.memory,c.observe,0x39688du,ecx+0x48u,u32(c.memory,ecx+0x40u));
        ecx=i+1u;eax=channels;
    }
}

inline void trim_frame_edges(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    low16(eax,u16(c.memory,esi+0x9cu));
    edi=u32(c.memory,ebp+0xcu);store16(c.memory,c.observe,0x3968a5u,edi,eax);
    ecx=u32(c.memory,esi+0x384u)-u32(c.memory,esi+0x380u);
    if(signed_word(ecx)>0) {
        ecx>>=1u;eax-=ecx;
        store16(c.memory,c.observe,0x3968bcu,edi,eax);
        store(c.memory,c.observe,0x3968c3u,ebp+8u,0u);
        const auto channels=u16(c.memory,esi+0x58u);
        if(channels)edx=ecx*4u;
        for(unsigned i=0;i<channels;++i) {
            eax=u32(c.memory,esi+0x3a0u)+i*0x70u;
            store(c.memory,c.observe,0x3968d8u,eax+0x3cu,u32(c.memory,eax+0x3cu)+edx);
            store16(c.memory,c.observe,0x3968dbu,eax+0x38u,u16(c.memory,eax+0x38u)+ecx);
            store(c.memory,c.observe,0x3968dfu,ebp+8u,i+1u);eax=i+1u;
        }
    }
    eax=u32(c.memory,esi+0x384u)-u32(c.memory,esi+0x388u);
    if(signed_word(eax)>0) {
        eax>>=1u;
        store16(c.memory,c.observe,0x396902u,edi,u16(c.memory,edi)+eax);
    }
    const auto stage=u32(c.memory,esi+0x48u);
    compare_flags(c.abi,stage,3u);
    if(stage==3u) {
        c.push(0x39690bu,esi);c.push(0x39690cu,0x396911u);c.owner(0x39690cu,0x396520u,4u);
    } else {
        compare_flags(c.abi,u32(c.memory,esi+0x50u),1u);
        if(u32(c.memory,esi+0x50u)==1u) {
            eax=u32(c.memory,esi+0x9cu);
            store(c.memory,c.observe,0x39691fu,esi+0x3b8u,eax);
        }
    }
}

inline std::array<float,4> rotate_overlap(float sine,float cosine,float first,float second) {
    std::array<float,4> words;
    // Keep the original rounded x87 products and the operand order of the
    // four stores. In particular the two subtraction operands differ.
    asm volatile(
        "flds %5; flds %4;"
        "fld %%st(1); fmuls %7; fld %%st(1); fmuls %6;"
        "fld %%st(0); fadd %%st(2),%%st; fstps %0;"
        "fld %%st(2); fmuls %7; fld %%st(4); fmuls %6;"
        "fld %%st(1); fsub %%st(1),%%st; fstps %1;"
        "fld %%st(3); fsub %%st(3),%%st; fstps %2;"
        "fadd %%st(1),%%st; fstps %3;"
        "fstp %%st(0); fstp %%st(0); fstp %%st(0); fstp %%st(0); fstp %%st(0)"
        :"=&m"(words[0]),"=&m"(words[1]),"=&m"(words[2]),"=&m"(words[3])
        :"m"(sine),"m"(cosine),"m"(first),"m"(second)
        :"st","st(1)","st(2)","st(3)","st(4)","st(5)","st(6)");
    return words;
}

inline std::uint32_t move_coefficient_cursor(const M &memory,std::uint32_t workspace,
    std::uint32_t start,std::uint32_t end) {
    auto cursor=signed_word(start);
    const auto limit=signed_word(end);
    auto crossed=[&](std::uint32_t field) {
        const auto edge=signed_word(u32(memory,workspace+field));
        if(cursor>=edge)return 0u;
        const auto step=std::min(limit,edge)-cursor;
        cursor+=step;
        return std::uint32_t(step);
    };
    const auto before_window=crossed(0xa0u);
    const auto within_window=crossed(0x390u);
    const auto after_window=crossed(0x394u);
    return before_window-within_window-after_window;
}

inline void skip_overlap_channels(Call &c,FP fp,std::uint32_t count,bool blend) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,0u,2u);store(c.memory,c.observe,0x396969u,ebp+8u,0u);
    if(!channels)return;

    const auto lanes=blend?7u:2u;
    if(c.abi.x87_depth+lanes>8u)throw FormatError("WMA overlap exceeds the original x87 stack extent");
    Floating floating(c.abi,fp);
    float sine=0.0f,cosine=0.0f;
    for(unsigned i=0;i<channels;++i) {
        ecx=u32(c.memory,esi+0x3a0u)+i*0x70u;
        const auto position=s16(c.memory,ecx+0x38u);
        const auto available=u32(c.memory,esi+0x390u)-position;
        const auto admitted=std::min(signed_word(available),signed_word(count));
        store(c.memory,c.observe,0x396995u,ebp-8u,available);
        if(signed_word(available)>=signed_word(count))store(c.memory,c.observe,0x39699au,ebp-8u,count);
        const auto words=std::uint16_t(admitted);
        const auto delta=move_coefficient_cursor(c.memory,esi,position,position+count);
        store(c.memory,c.observe,0x3969eeu,ecx+0x3cu,u32(c.memory,ecx+0x3cu)+delta*4u);
        store(c.memory,c.observe,0x3969fau,ecx+0x48u,u32(c.memory,ecx+0x48u)+channels*words*2u);
        store16(c.memory,c.observe,0x396a09u,ecx+0x38u,position+count);
        edx=count;
        if(blend) {
            if(!words)throw FormatError("WMA overlap has no available coefficient words");
            const auto span=std::min(signed_word(u32(c.memory,esi+0x380u)),signed_word(u32(c.memory,esi+0x384u)));
            const auto first=u32(c.memory,ecx+0x4cu),second=u32(c.memory,ecx+0x50u);
            store(c.memory,c.observe,0x396a24u,ebp-0x10u,first);
            store(c.memory,c.observe,0x396a2au,ebp-0xcu,second);
            const auto ratio=span/words;
            edx=std::uint32_t(span%words);
            if(ratio==1) {sine=0.0f;cosine=1.0f;}
            else if(ratio==2) {sine=cosine=std::bit_cast<float>(0x3f3504f3u);} // original 46A794
            constexpr std::array<std::uint32_t,4> sites{0x396a5eu,0x396a6fu,0x396a76u,0x396a7bu};
            const auto result=rotate_overlap(sine,cosine,std::bit_cast<float>(first),std::bit_cast<float>(second));
            for(unsigned j=0;j<result.size();++j)
                store(c.memory,c.observe,sites[j],ecx+0x4cu+j*4u,std::bit_cast<std::uint32_t>(result[j]));
        }
        store(c.memory,c.observe,0x396a84u,ebp+8u,i+1u);ecx=i+1u;eax=channels;
    }
    ebx=0;
    floating.clear_c1();
}

inline void skip_overlap(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edx=u16(c.memory,edi);
    const bool blend=signed_word(ecx)<signed_word(edx);
    const auto count=std::uint16_t(blend?ecx:edx);
    if(blend) {
        ecx=count;
        store(c.memory,c.observe,0x396956u,ebp-4u,1u);
        store(c.memory,c.observe,0x39695fu,ebp+0xcu,count);
        store16(c.memory,c.observe,0x396962u,edi,edx-count);
    } else {
        store(c.memory,c.observe,0x396942u,ebp+0xcu,count);
        store16(c.memory,c.observe,0x396945u,edi,0u);
        store(c.memory,c.observe,0x396948u,ebp-4u,0u);
    }
    skip_overlap_channels(c,fp,count,blend);
    if(blend) {
        eax=s16(c.memory,u32(c.memory,esi+0x3a0u)+0x38u);
        ecx=u32(c.memory,esi+0x390u);
        if(signed_word(eax)<signed_word(ecx)) {
            ecx-=eax;
            const auto skipped=std::min(signed_word(ecx),std::int32_t(count));
            store(c.memory,c.observe,0x396ac8u,esi+0x428u,u32(c.memory,esi+0x428u)+std::uint16_t(skipped)*4u);
        }
    }
    eax=count;
    store(c.memory,c.observe,0x396ad2u,esi+0x3b8u,u32(c.memory,esi+0x3b8u)-count);
    const auto stage=u32(c.memory,esi+0x48u);
    compare_flags(c.abi,stage,3u);
    if(stage==3u)store(c.memory,c.observe,0x396adeu,esi+0x48u,1u);
}

// 396853 establishes the output cursors, trims the frame's head and tail,
// then accounts for the pending overlap before samples reach the renderer.
inline void frame_output(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x396853u,ebp);ebp=esp;esp-=16u;c.push(0x396859u,ebx);
    c.push(0x39685au,esi);esi=u32(memory,ebp+8u);c.push(0x39685eu,edi);ebx=edi=0;
    reset_frame_channels(c);
    trim_frame_edges(c);
    ecx=u32(memory,esi+0x3b8u);compare_flags(abi,ecx,0u);
    store(memory,observe,0x39692du,esi+0x50u,0u);
    if(ecx)skip_overlap(c,fp);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_frame_output

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_frame_output_kernels() {
    using namespace pcm_frame_output;
    static constexpr Kernel entries[]{
        {0x396520u,source_eligibility::run<select_initial_overlap>},
        {0x396853u,frame_output,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
