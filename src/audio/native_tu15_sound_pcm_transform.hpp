#pragma once

#include "audio/native_tu15_sound_pcm_fft.hpp"

namespace halo2::native_tu15_sound::pcm_transform {
using pcm_fft::read_operand;
using pcm_fft::write_operand;
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;

struct Rotation {
    long double sine{},cosine{};
    float first{},second{},step{},post_sine{},post_cosine{};
};

inline Rotation table_rotation(Call &c,float scale,std::uint32_t points) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Rotation rotation;
    write_operand(c,0x39b500u,ebp+16u,scale);
    edx=u32(c.memory,0x3a52e0u+(points>>7u)*4u);
    const auto sin0=f32(c.memory,edx),cos0=f32(c.memory,edx+4u);
    const auto sin1=f32(c.memory,edx+8u),cos1=f32(c.memory,edx+12u);
    rotation.post_sine=f32(c.memory,edx+0x14u);
    write_operand(c,0x39b518u,ebp-0x18u,rotation.post_sine);
    rotation.post_cosine=f32(c.memory,edx+0x10u);
    write_operand(c,0x39b520u,ebp-0x1cu,rotation.post_cosine);
    const auto step=f32(c.memory,edx+0x28u);
    asm volatile(
        "flds %[scale]; fmuls %[cos0];"
        "flds %[scale]; fmuls %[sin0]; fchs; fstps %[first];"
        "flds %[scale]; fmuls %[cos1]; fstps %[second];"
        "flds %[scale]; fmuls %[sin1];"
        "flds %[step_input]; fchs; fstps %[step]; fstpt %[sine]; fstpt %[cosine]"
        :[first]"=&m"(rotation.first),[second]"=&m"(rotation.second),[step]"=&m"(rotation.step),
         [sine]"=&m"(rotation.sine),[cosine]"=&m"(rotation.cosine)
        :[scale]"m"(scale),[sin0]"m"(sin0),[cos0]"m"(cos0),[sin1]"m"(sin1),
         [cos1]"m"(cos1),[step_input]"m"(step):"st");
    write_operand(c,0x39b528u,ebp+12u,rotation.first);
    write_operand(c,0x39b531u,ebp-12u,rotation.second);
    write_operand(c,0x39b53fu,ebp+16u,rotation.step);
    return rotation;
}

inline Rotation computed_rotation(Call &c,float scale,double scale_double,std::int32_t points) {
    const auto ebp=c.abi.gp[5];
    const auto first_angle=read_operand<double>(c.memory,0x421400u);
    const auto second_angle=read_operand<double>(c.memory,0x4213f8u);
    const auto step_angle=read_operand<double>(c.memory,0x4213f0u);
    const auto post_scale=f32(c.memory,0x46a0d4u);
    Rotation rotation;
    double reciprocal,angle;
    asm volatile(
        "flds %[scale]; fildl %[points]; fld1; fdiv %%st(1),%%st; fstpl %[reciprocal]; fstp %%st(0);"
        "fldl %[reciprocal]; fmull %[first_angle]; fstl %[angle]; fcos; fmul %%st(1),%%st;"
        "fstp %%st(1); fldl %[angle]; fsin; fmull %[double_scale]; fstps %[first];"
        "fldl %[reciprocal]; fmull %[second_angle]; fld %%st(0); fcos;"
        "fmull %[double_scale]; fstps %[second]; fsin; fmull %[double_scale];"
        "fldl %[reciprocal]; fmull %[step_angle]; fld %%st(0); fsin;"
        "fadd %%st(0),%%st(0); fstps %[step]; fcos; fstps %[post_sine];"
        "flds %[step]; fmuls %[post_scale]; fstps %[post_cosine]; fstpt %[sine]; fstpt %[cosine]"
        :[reciprocal]"=&m"(reciprocal),[angle]"=&m"(angle),
         [first]"=&m"(rotation.first),[second]"=&m"(rotation.second),[step]"=&m"(rotation.step),
         [post_sine]"=&m"(rotation.post_sine),[post_cosine]"=&m"(rotation.post_cosine),
         [sine]"=&m"(rotation.sine),[cosine]"=&m"(rotation.cosine)
        :[scale]"m"(scale),[points]"m"(points),[double_scale]"m"(scale_double),
         [first_angle]"m"(first_angle),[second_angle]"m"(second_angle),[step_angle]"m"(step_angle),
         [post_scale]"m"(post_scale):"st");
    write_operand(c,0x39b54bu,ebp-0x30u,reciprocal);
    write_operand(c,0x39b559u,ebp-0x28u,angle);
    write_operand(c,0x39b56au,ebp+12u,rotation.first);
    write_operand(c,0x39b57du,ebp-12u,rotation.second);
    write_operand(c,0x39b594u,ebp+16u,rotation.step);
    write_operand(c,0x39b599u,ebp-0x18u,rotation.post_sine);
    write_operand(c,0x39b5a5u,ebp-0x1cu,rotation.post_cosine);
    return rotation;
}

struct InputPair {
    float first{},second{},next_sine{},next_cosine{},old_cosine{};
};

inline InputPair rotate_input(float lo,float hi,const Rotation &r,bool reversed) {
    InputPair pair;
    // The second half uses interleaved inputs and reverses the last sum's
    // operands. Keep the x87 order and each single-precision spill.
    asm volatile(
        "fldt %[cosine]; fldt %[sine]; flds %[hi]; flds %[lo];"
        "fld %%st(0); fmul %%st(4),%%st; fld %%st(2); fmuls %[first];"
        "fsubrp %%st,%%st(1); fstps %[out0];"
        "fmuls %[first]; fld %%st(1); fmul %%st(4),%%st;"
        "test %[reversed],%[reversed]; jz 1f; fxch %%st(1); 1:"
        "faddp %%st,%%st(1); fstps %[out1]; fstp %%st(0);"
        "flds %[step]; fmuls %[first]; fsubrs %[second]; fstps %[next_sine];"
        "flds %[step]; fmul %%st(2),%%st; fadd %%st(1),%%st; fstps %[next_cosine];"
        "fstp %%st(0); fstps %[old_cosine]"
        :[out0]"=&m"(pair.first),[out1]"=&m"(pair.second),[next_sine]"=&m"(pair.next_sine),
         [next_cosine]"=&m"(pair.next_cosine),[old_cosine]"=&m"(pair.old_cosine)
        :[hi]"m"(hi),[lo]"m"(lo),[first]"m"(r.first),[second]"m"(r.second),[step]"m"(r.step),
         [sine]"m"(r.sine),[cosine]"m"(r.cosine),[reversed]"r"(unsigned(reversed))
        :"st","cc");
    return pair;
}

inline void pre_rotate(Call &c,Rotation &rotation,std::uint32_t pairs) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    for(unsigned half=0;half<2u;++half) {
        if(!half)store(c.memory,c.observe,0x39b5b8u,ebp-0x24u,pairs);
        for(auto remaining=pairs;remaining;--remaining) {
            const auto lo=f32(c.memory,esi);
            float hi;
            if(half)hi=f32(c.memory,esi+4u);
            else {
                hi=f32(c.memory,ecx);edx=u32(c.memory,ebp-0x14u);
                const auto copied=u32(c.memory,esi+4u);
                store(c.memory,c.observe,0x39b5c3u,edx,copied);
                store(c.memory,c.observe,0x39b5c9u,ebp-0x14u,edx-8u);
                ecx-=8u;
            }
            const auto pair=rotate_input(lo,hi,rotation,half!=0u);
            write_operand(c,half?0x39b62fu:0x39b5d9u,esi,pair.first);
            esi+=8u;
            if(!half)store(c.memory,c.observe,0x39b5deu,ebp-0x24u,remaining-1u);
            write_operand(c,half?0x39b63eu:0x39b5eau,esi-4u,pair.second);
            write_operand(c,half?0x39b64cu:0x39b5f8u,ebp-8u,pair.next_sine);
            write_operand(c,half?0x39b656u:0x39b602u,ebp-4u,pair.next_cosine);
            write_operand(c,half?0x39b65eu:0x39b60au,ebp-12u,pair.old_cosine);
            write_operand(c,half?0x39b667u:0x39b613u,ebp+12u,pair.next_cosine);
            rotation.sine=rotation.first;rotation.cosine=pair.next_sine;
            rotation.first=pair.next_cosine;rotation.second=pair.old_cosine;
            if(half)ecx=std::bit_cast<std::uint32_t>(pair.next_cosine);
        }
    }
}

struct OutputPair {
    float left_even{},right_odd{},next_sine{},next_cosine{},previous_sine{},left_odd{},right_even{};
};

inline OutputPair rotate_output(float lo0,float lo1,float hi0,float hi1,const Rotation &r) {
    OutputPair pair;
    asm volatile(
        "fldt %[sine]; flds %[lo0]; flds %[lo1];"
        "fld %%st(1); fmul %%st(3),%%st; fld %%st(1); fmuls %[first];"
        "fsubrp %%st,%%st(1); fstps %[left_even];"
        "flds %[first]; fchs; fmul %%st(2),%%st; fld %%st(1); fmul %%st(4),%%st;"
        "fsubrp %%st,%%st(1); fstps %[right_odd]; fstp %%st(0); fstp %%st(0);"
        "flds %[step]; fmuls %[first]; fsubrs %[post_sine]; fstps %[next_sine];"
        "flds %[step]; fmul %%st(1),%%st; fadds %[post_cosine]; fstps %[next_cosine];"
        "fstps %[previous_sine];"
        "flds %[hi0]; fmuls %[next_sine]; flds %[next_cosine]; fmuls %[hi1];"
        "faddp %%st,%%st(1); fstps %[left_odd];"
        "flds %[next_cosine]; fchs; fmuls %[hi0]; flds %[next_sine]; fmuls %[hi1];"
        "faddp %%st,%%st(1); fstps %[right_even]"
        :[left_even]"=&m"(pair.left_even),[right_odd]"=&m"(pair.right_odd),
         [next_sine]"=&m"(pair.next_sine),[next_cosine]"=&m"(pair.next_cosine),
         [previous_sine]"=&m"(pair.previous_sine),[left_odd]"=&m"(pair.left_odd),
         [right_even]"=&m"(pair.right_even)
        :[sine]"m"(r.sine),[lo0]"m"(lo0),[lo1]"m"(lo1),[hi0]"m"(hi0),[hi1]"m"(hi1),
         [first]"m"(r.first),[step]"m"(r.step),[post_sine]"m"(r.post_sine),[post_cosine]"m"(r.post_cosine)
        :"st");
    return pair;
}

inline void post_rotate(Call &c,Rotation &rotation) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edx=u32(c.memory,ebp-0x2cu);
    ecx=ebx;eax=ebx+edi*4u-8u;
    rotation.sine=1.0L;rotation.first=0.0f;
    store(c.memory,c.observe,0x39b688u,ebp+12u,0u);
    while(std::bit_cast<std::int32_t>(edx)>0) {
        const auto hi0=f32(c.memory,eax),hi1=f32(c.memory,eax+4u);
        store(c.memory,c.observe,0x39b69eu,ebp+8u,std::bit_cast<std::uint32_t>(hi0));
        store(c.memory,c.observe,0x39b6a8u,ebp-0x2cu,std::bit_cast<std::uint32_t>(hi1));
        const auto pair=rotate_output(f32(c.memory,ecx),f32(c.memory,ecx+4u),hi0,hi1,rotation);
        write_operand(c,0x39b6b5u,ecx,pair.left_even);
        ecx+=8u;
        write_operand(c,0x39b6c7u,eax+4u,pair.right_odd);
        write_operand(c,0x39b6d7u,ebp-8u,pair.next_sine);
        write_operand(c,0x39b6e2u,ebp-0x1cu,rotation.first);
        write_operand(c,0x39b6e5u,ebp-4u,pair.next_cosine);
        write_operand(c,0x39b6ebu,ebp-0x18u,pair.previous_sine);
        write_operand(c,0x39b6eeu,ebp+12u,pair.next_cosine);
        rotation.post_cosine=rotation.first;rotation.post_sine=pair.previous_sine;
        rotation.first=pair.next_cosine;rotation.sine=pair.next_sine;
        write_operand(c,0x39b702u,ecx-4u,pair.left_odd);
        write_operand(c,0x39b715u,eax,pair.right_even);
        eax-=8u;--edx;
    }
}

// 39B4AD rotates the coefficient pairs into the complex FFT and maps the
// in-place transform back to the decoder's mirrored sample layout.
inline void transform(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x39b4adu,ebp);ebp=esp;esp-=0x30u;
    const auto workspace=u32(memory,ebp+8u);
    store(memory,observe,0x39b4b6u,ebp-0x10u,0u);
    c.push(0x39b4bau,ebx);c.push(0x39b4bbu,esi);c.push(0x39b4bcu,edi);
    edi=u32(memory,workspace+0x60u);
    const auto points=std::bit_cast<std::int32_t>(edi);
    store(memory,observe,0x39b4cau,ebp-0x24u,edi);
    const auto exponent=edi?std::bit_width(edi)-1u:0u;
    for(unsigned i=1;i<=exponent;++i)store(memory,observe,0x39b4cfu,ebp-0x10u,i);
    const auto scale=f32(memory,ebp+16u);
    const auto pairs=std::uint32_t(points/2/2);
    Rotation rotation;
    {
        Floating floating(abi,fp);
        double scale_double;
        asm volatile("flds %1; fstpl %0":"=m"(scale_double):"m"(scale):"st");
        ebx=u32(memory,ebp+12u);
        write_operand(c,0x39b4e7u,ebp-0x20u,scale_double);
        ecx=ebx+edi*4u-4u;esi=ebx;
        store(memory,observe,0x39b4f0u,ebp-0x2cu,ecx);
        store(memory,observe,0x39b4f3u,ebp-0x14u,ecx);
        if(points>=64 && points<=2048)rotation=table_rotation(c,scale,edi);
        else rotation=computed_rotation(c,scale,scale_double,points);
        eax=pairs;edx=std::uint32_t((points/2)>>31);
        logic_flags(abi,eax,4u);
        store(memory,observe,0x39b5afu,ebp-0x2cu,pairs);
        if(std::bit_cast<std::int32_t>(pairs)>0)pre_rotate(c,rotation,pairs);
        floating.clear_c1();
    }
    eax=exponent-1u;
    Flags flags;flags.load(abi.eflags);flags.increment(exponent,4u,true);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    c.push(0x39b674u,eax);eax=workspace;c.push(0x39b678u,ebx);
    c.push(0x39b679u,0x39b67fu);c.owner(0x39b679u,u32(memory,workspace+0x400u),8u);
    {
        Floating floating(abi,fp);
        post_rotate(c,rotation);
        floating.clear_c1();
    }
    eax=u32(memory,ebp+20u);
    edi=c.pop();esi=c.pop();ebx=c.pop();
    if(eax)store(memory,observe,0x39b72du,eax,0u);
    eax=0;logic_flags(abi,eax,4u);
    esp=ebp;ebp=c.pop();pop_return(memory,abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_transform

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_transform_kernels() {
    static constexpr Kernel entries[]{
        {0x39b2b1u,pcm_fft::transform,{0xffu,0u,0xffu},true},
        {0x39b4adu,pcm_transform::transform,{0xffu,0u,0xffu},true},
    };
    return entries;
}
}
