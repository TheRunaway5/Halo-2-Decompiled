#pragma once

#include "audio/native_tu15_sound_eligibility.hpp"

namespace halo2::native_tu15_sound::pcm_fft {
using source_eligibility::Call;
using source_eligibility::compare_flags;

template<class T>
inline T read_operand(const M &memory,std::uint32_t address) {
    std::array<std::byte,sizeof(T)> bytes;
    memory.read(address,bytes);
    return std::bit_cast<T>(bytes);
}

template<class T>
inline void write_operand(Call &c,std::uint32_t site,std::uint32_t address,const T &value) {
    const auto bytes=std::as_bytes(std::span(&value,1));
    SourcePhysicsContactRecordStore record{site,address,std::vector<std::byte>(bytes.size()),
        {bytes.begin(),bytes.end()}};
    c.memory.read(address,record.before);
    c.memory.write(address,record.written);
    if(c.observe)c.observe(record);
}

inline __m128 add(__m128 left,__m128 right) {
    asm volatile("addps %1,%0":"+x"(left):"x"(right));return left;
}
inline __m128 subtract(__m128 left,__m128 right) {
    asm volatile("subps %1,%0":"+x"(left):"x"(right));return left;
}
inline __m128 multiply(__m128 left,__m128 right) {
    asm volatile("mulps %1,%0":"+x"(left):"x"(right));return left;
}
inline __m128 replace_low_pair(__m128 value,std::uint64_t low) {
    std::memcpy(&value,&low,sizeof(low));return value;
}
inline std::uint64_t low_pair(__m128 value) {
    std::uint64_t low;std::memcpy(&low,&value,sizeof(low));return low;
}

struct Twiddle {
    long double twice_sine{},sine{},cosine{};
    std::uint16_t status{};

    explicit Twiddle(std::int16_t points) {
        asm volatile(
            "filds %[points]; fldpi; fdivp %%st,%%st(1); fsincos; fxch %%st(1); fchs;"
            "fld %%st(0); fadd %%st(0),%%st(0); fnstsw %[status];"
            "fstpt %[twice]; fstpt %[sine]; fstpt %[cosine]"
            :[twice]"=m"(twice_sine),[sine]"=m"(sine),[cosine]"=m"(cosine),[status]"=m"(status)
            :[points]"m"(points):"st");
    }

    // Repeated angle doubling is carried in extended precision. The SSE
    // butterflies see four independently rounded m32 twiddle operands.
    void next(Call &c,__m128 &initial,__m128 &rotation) {
        float sin_step,cos_step,double_step,negated_step;
        asm volatile(
            "fldt %[cosine]; fldt %[sine]; fldt %[twice];"
            "fld %%st(0); fmulp %%st,%%st(2); fmulp %%st,%%st(2);"
            "fld1; fsubp %%st,%%st(1); fxch %%st(1); fld %%st(0); fadd %%st(0),%%st(0);"
            "fld %%st(1); fstps %[sin_step]; fld %%st(2); fstps %[cos_step];"
            "fsts %[double_step]; fchs; fsts %[negated_step]; fchs; fnstsw %[status];"
            "fstpt %[twice]; fstpt %[sine]; fstpt %[cosine]"
            :[twice]"+m"(twice_sine),[sine]"+m"(sine),[cosine]"+m"(cosine),[status]"=m"(status),
             [sin_step]"=m"(sin_step),[cos_step]"=m"(cos_step),[double_step]"=m"(double_step),
             [negated_step]"=m"(negated_step)
            : :"st");
        const auto sp=c.abi.gp[4];
        write_operand(c,0x39b317u,sp+12u,sin_step);
        write_operand(c,0x39b31du,sp+4u,cos_step);
        store(c.memory,c.observe,0x39b321u,sp,0x3f800000u);
        initial=read_operand<__m128>(c.memory,sp);
        store(c.memory,c.observe,0x39b32cu,sp,0u);
        write_operand(c,0x39b333u,sp+4u,double_step);
        write_operand(c,0x39b339u,sp+12u,negated_step);
        rotation=read_operand<__m128>(c.memory,sp);
    }
};

inline void permute(Call &c,__m128 (&x)[8]) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ecx=0;edi>>=1u;ebx=esi+edi*4u;
    do {
        if(eax<ecx) {
            x[0]=replace_low_pair(x[0],read_operand<std::uint64_t>(c.memory,esi+eax*4u));
            x[1]=replace_low_pair(x[1],read_operand<std::uint64_t>(c.memory,esi+ecx*4u));
            x[2]=replace_low_pair(x[2],read_operand<std::uint64_t>(c.memory,ebx+eax*4u+8u));
            x[3]=replace_low_pair(x[3],read_operand<std::uint64_t>(c.memory,ebx+ecx*4u+8u));
            write_operand(c,0x39b46du,esi+ecx*4u,low_pair(x[0]));
            write_operand(c,0x39b471u,esi+eax*4u,low_pair(x[1]));
            write_operand(c,0x39b475u,ebx+ecx*4u+8u,low_pair(x[2]));
            write_operand(c,0x39b47au,ebx+eax*4u+8u,low_pair(x[3]));
        }
        x[0]=replace_low_pair(x[0],read_operand<std::uint64_t>(c.memory,esi+eax*4u+8u));
        x[1]=replace_low_pair(x[1],read_operand<std::uint64_t>(c.memory,ebx+ecx*4u));
        write_operand(c,0x39b488u,ebx+ecx*4u,low_pair(x[0]));
        write_operand(c,0x39b48cu,esi+eax*4u+8u,low_pair(x[1]));
        edx=edi>>1u;
        while(edx<=ecx) {ecx-=edx;edx>>=1u;}
        ecx+=edx;eax+=4u;
        compare_flags(c.abi,eax,edi);
    }while(eax<edi);
}

inline void butterflies(Call &c,__m128 (&x)[8],Twiddle &twiddle) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto zero=_mm_setzero_ps();
    do {
        twiddle.next(c,x[7],x[6]);
        eax=0;edx=ecx>>1u;
        x[4]=subtract(zero,x[7]);
        x[4]=_mm_shuffle_ps(x[4],x[7],0xdf);
        x[4]=_mm_shuffle_ps(x[4],x[4],0xca);
        x[5]=zero;
        do {
            const auto lo=esi+eax*4u,hi=esi+edx*4u;
            x[0]=read_operand<__m128>(c.memory,lo);
            x[1]=read_operand<__m128>(c.memory,hi);
            x[2]=add(x[0],x[1]);
            x[0]=subtract(x[0],x[1]);
            x[3]=multiply(_mm_shuffle_ps(x[0],x[0],0xbe),x[4]);
            write_operand(c,0x39b375u,lo,x[2]);
            eax+=ecx;
            x[0]=_mm_movelh_ps(x[0],x[3]);
            x[3]=_mm_movehl_ps(x[3],x[5]);
            x[0]=add(x[0],x[3]);
            write_operand(c,0x39b384u,hi,x[0]);
            edx+=ecx;
        }while(eax<edi);
        eax=4;edx=ecx>>1u;
        while(eax<edx) {
            ebx=eax;edx+=eax;
            for(unsigned pair=0;pair<2u;++pair) {
                x[0]=multiply(x[7],x[6]);x[0]=_mm_shuffle_ps(x[0],x[0],0x4e);
                x[7]=_mm_shuffle_ps(x[7],x[7],0xb1);x[7]=add(x[7],x[0]);
            }
            x[4]=_mm_shuffle_ps(x[7],x[7],0x50);
            x[3]=_mm_unpackhi_ps(subtract(zero,x[7]),x[7]);
            do {
                const auto lo=esi+eax*4u,hi=esi+edx*4u;
                x[0]=read_operand<__m128>(c.memory,lo);
                x[1]=read_operand<__m128>(c.memory,hi);
                x[2]=add(x[0],x[1]);
                x[0]=subtract(x[0],x[1]);
                x[1]=x[0];x[0]=multiply(x[0],x[4]);
                write_operand(c,0x39b3e8u,lo,x[2]);
                eax+=ecx;
                x[1]=multiply(_mm_shuffle_ps(x[1],x[1],0xb1),x[3]);
                x[0]=add(x[0],x[1]);
                write_operand(c,0x39b3f8u,hi,x[0]);
                edx+=ecx;
            }while(eax<=edi);
            eax=ebx+4u;edx=ecx>>1u;
        }
        ecx=edx;
    }while(ecx>4u);
}

// 39B2B1 uses the in-place SSE butterflies only for an aligned buffer.
// Its scalar owner receives the original call frame when alignment differs.
inline void transform(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x39b2b1u,ebp);ebp=esp;
    c.push(0x39b2b4u,ebx);c.push(0x39b2b5u,esi);c.push(0x39b2b6u,edi);
    esi=u32(memory,ebp+8u);ecx=u32(memory,ebp+12u);
    source_eligibility::logic_flags(abi,esi&15u,4u);
    if(esi&15u) {
        c.push(0x39b2c5u,ecx);c.push(0x39b2c6u,esi);
        c.push(0x39b2c7u,0x39b2ccu);c.owner(0x39b2c7u,0x39afd1u,8u);
    } else {
        edi=2u<<(ecx&31u);ecx=edi;
        compare_flags(abi,edi,4u);
        if(std::bit_cast<std::int32_t>(edi)>4) {
            Floating floating(abi,fp);
            __m128 x[8];
            for(unsigned i=0;i<std::size(x);++i)x[i]=xmm(abi,i);
            eax=edi>>1u;c.push(0x39b2e7u,eax);
            Twiddle twiddle(std::bit_cast<std::int16_t>(std::uint16_t(u16(memory,esp))));
            eax=c.pop();esp-=16u;
            store(memory,observe,0x39b2fdu,esp+8u,0u);
            butterflies(c,x,twiddle);
            // The physical EMMS clears the register tags and resets TOP.
            abi.x87_status=std::uint16_t((abi.x87_status&~0x3e00u)|(twiddle.status&0x600u));
            abi.x87_depth=0;
            esp+=16u;
            if(ecx>2u) {
                eax=0;
                do {
                    const auto cursor=esi+eax*4u;
                    x[0]=read_operand<__m128>(memory,cursor);
                    x[1]=_mm_movehl_ps(_mm_setzero_ps(),x[0]);
                    x[0]=_mm_shuffle_ps(x[0],x[1],0xe4);
                    x[2]=add(x[0],x[1]);x[0]=subtract(x[0],x[1]);
                    x[2]=_mm_movelh_ps(x[2],x[0]);
                    write_operand(c,0x39b43eu,cursor,x[2]);
                    eax+=4u;
                }while(eax<edi);
            }
            permute(c,x);
            for(unsigned i=0;i<std::size(x);++i)set_xmm(abi,i,x[i]);
        }
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();ebp=c.pop();
    pop_return(memory,abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_fft
