#pragma once

#include "audio/native_tu15_sound_pcm_decoder.hpp"

namespace halo2::native_tu15_sound::pcm_configuration {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;

constexpr std::uint32_t mantissa_table=0x56f23cu,exponent_table=0x56ee3cu;

// 39BAFC builds the two inverse fourth-root tables used by WMA coefficient
// expansion. The two square roots, reciprocal and single-precision store
// use the source caller's x87 precision and rounding control.
inline void inverse_root_tables(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    Floating floating(abi,fp);
    if(abi.x87_depth>6u)throw FormatError("PCM coefficient tables require two free x87 slots");
    std::array<std::byte,8> literal;
    memory.read(0x46a1d0u,literal);
    const auto numerator=std::bit_cast<double>(literal);
    c.push(0x39bafcu,ebp);ebp=esp;c.push(0x39baffu,ecx);
    const auto emit=[&](std::uint32_t bits,std::uint32_t scratch,std::uint32_t site,std::uint32_t address) {
        ecx=bits;
        store(memory,observe,scratch,ebp-4u,ecx);
        float coefficient;
        asm volatile("fldl %2\n\tflds %1\n\tfsqrt\n\tfsqrt\n\tfdivr %%st(1), %%st\n\tfstps %0\n\tfstp %%st(0)"
            :"=m"(coefficient):"m"(bits),"m"(numerator):"st","st(1)");
        store(memory,observe,site,address,std::bit_cast<std::uint32_t>(coefficient));
    };
    for(eax=0;eax<4096u;) {
        const auto bits=(eax|0x7f000u)<<11u;
        ++eax;
        emit(bits,0x39bb13u,0x39bb25u,mantissa_table+4u*eax);
    }
    for(eax=1;eax<255u;) {
        const auto bits=eax<<23u;
        ++eax;
        emit(bits,0x39bb36u,0x39bb48u,exponent_table+4u*eax);
    }
    floating.clear_c1();
    compare_flags(abi,eax,255u);
    esp=ebp;ebp=c.pop();pop_return(memory,abi,4u);
}

// Keep the extended bitrate ratio alive across the first rounded store.
// The stereo multiplier operates on the extended ratio in the original.
inline void store_bitrate_ratios(Call &c,FP fp,std::uint32_t workspace,std::uint32_t average_bytes,
    std::uint32_t samples_per_second,std::uint32_t channels) {
    Floating floating(c.abi,fp);
    if(c.abi.x87_depth==8u)throw FormatError("PCM bitrate requires a free x87 slot");
    const auto bits_per_byte=f32(c.memory,0x46a128u);
    long double ratio;
    asm volatile("fildl %1\n\tfmuls %2\n\tfidivl %3\n\tfstpt %0"
        :"=m"(ratio):"m"(average_bytes),"m"(bits_per_byte),"m"(samples_per_second):"st");
    const auto rounded=std::bit_cast<std::uint32_t>(floating.store_single(ratio));
    store(c.memory,c.observe,0x396ccau,workspace+0x34u,rounded);
    store(c.memory,c.observe,0x396ccdu,workspace+0x38u,rounded);
    if(channels>1u) {
        const auto stereo_weight=f32(c.memory,0x46a85cu);
        volatile long double scaled=ratio*static_cast<long double>(stereo_weight);
        store(c.memory,c.observe,0x396cd8u,workspace+0x38u,
            std::bit_cast<std::uint32_t>(floating.store_single(scaled)));
    } else floating.clear_c1();
}

inline std::uint32_t entropy_status(Call &c,FP fp,std::uint32_t ratio,std::uint32_t threshold) {
    Floating floating(c.abi,fp);
    const auto status=physics_solver_detail::compare(f32(c.memory,ratio),f32(c.memory,threshold));
    auto &saved=c.abi.x87_status;
    saved=std::uint16_t((saved&~0x4700u)|(status&0x4500u));
    return (saved&~0x3fu)|source_x87_exception_flags();
}

inline void configure_geometry(Call &c,FP fp,std::uint32_t channels,std::uint32_t average_bytes) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto rate=u32(c.memory,ebp+0x14u);
    const auto samples_per_second=rate*channels;
    const auto stride=edi;
    const auto subframes=u32(c.memory,esi+0x80u);
    const auto set=[&](std::uint32_t site,std::uint32_t offset,std::uint32_t value) {
        store(c.memory,c.observe,site,esi+offset,value);
    };
    store(c.memory,c.observe,0x396cb3u,ebp+0x18u,samples_per_second);
    set(0x396cb6u,0x54u,rate);
    store16(c.memory,c.observe,0x396cb9u,esi+0x58u,channels);
    set(0x396cc0u,0x5cu,2u);set(0x396cc7u,0x60u,stride);
    store_bitrate_ratios(c,fp,esi,average_bytes,samples_per_second,channels);
    const auto full_interval=2u*stride;
    const auto half_interval=stride/2u;
    set(0x396cecu,0x318u,full_interval);set(0x396cf2u,0x98u,full_interval);set(0x396cf8u,0x398u,full_interval);
    set(0x396d08u,0x38cu,0u);set(0x396d0fu,0x320u,half_interval);set(0x396d15u,0xa0u,half_interval);
    set(0x396d1bu,0x31cu,stride);set(0x396d21u,0x9cu,stride);set(0x396d27u,0x394u,stride);set(0x396d2du,0x390u,stride);
    set(0x396d33u,0x84u,full_interval/subframes);set(0x396d3eu,0x88u,stride/subframes);
    set(0x396d4cu,0x8cu,half_interval/subframes);
    set(0x396d6cu,0x90u,std::bit_width(subframes));
    set(0x396d81u,0x314u,std::bit_width(stride)-1u);
    const bool version_one=u32(c.memory,ebp+0xcu)==1u;
    set(version_one?0x396d89u:0x396d95u,0x32cu,version_one?3u:0u);
    const auto low=entropy_status(c,fp,esi+0x38u,0x46a214u);
    c.push(0x396da9u,100u);ecx=c.pop();
    set(0x396daeu,0x33cu,3u);
    edi=stride-(stride*9u)/100u;edx=(stride*9u)%100u;
    eax=u32(c.memory,esi+0x32cu);set(0x396dc0u,0x324u,eax);
    low16(eax,low);
    set(0x396dc8u,0x330u,edi);
    const auto below=[](std::uint32_t status) {
        const auto flags=status&0x500u;
        return flags==0x100u || flags==0x400u; // TEST AH,5 followed by JP.
    };
    logic_flags(c.abi,(low>>8u)&5u);
    set(0x396dd1u,0x328u,edi);
    ebx=1u;
    if(below(low)) {
        compare_flags(c.abi,rate,32000u);
        if(std::bit_cast<std::int32_t>(rate)>=32000)set(0x396de2u,0x33cu,1u);
    } else {
        const auto medium=entropy_status(c,fp,esi+0x38u,0x421384u);
        low16(eax,medium);
        logic_flags(c.abi,(medium>>8u)&5u);
        if(below(medium)) {
            compare_flags(c.abi,rate,32000u);
            if(std::bit_cast<std::int32_t>(rate)>=32000)set(0x396e03u,0x33cu,2u);
        }
    }
}

inline void finish_configuration(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,ebp+0x20u)<<3u;
    store(c.memory,c.observe,0x396e2cu,esi+0x18u,eax);
    std::uint32_t frame_bytes;
    {
        Floating floating(c.abi,fp);
        if(c.abi.x87_depth==8u)throw FormatError("PCM packet sizing requires a free x87 slot");
        const auto samples=u32(c.memory,esi+0x31cu);
        const auto ratio=f32(c.memory,esi+0x34u),byte_scale=f32(c.memory,0x46a1d8u);
        float scratch;std::uint16_t status;
        asm volatile("fildl %1\n\tfmuls %2\n\tfmuls %3\n\tfstps %0"
            :"=m"(scratch):"m"(samples),"m"(ratio),"m"(byte_scale):"st");
        store(c.memory,c.observe,0x396e38u,ebp+0x24u,std::bit_cast<std::uint32_t>(scratch));
        asm volatile("flds %2\n\tfistpl %0\n\tfnstsw %1"
            :"=m"(frame_bytes),"=m"(status):"m"(scratch):"st");
        c.abi.x87_status=std::uint16_t((c.abi.x87_status&~0x200u)|(status&0x200u));
    }
    store(c.memory,c.observe,0x396e3eu,ebp-8u,frame_bytes);
    const auto length_bits=std::bit_width(frame_bytes|1u)+1u;
    store(c.memory,c.observe,0x396e56u,esi+8u,length_bits);
    const auto packet_width=length_bits+11u;
    store(c.memory,c.observe,0x396e5cu,esi+0xcu,packet_width);
    c.push(0x396e5fu,32u);ecx=c.pop();
    eax=packet_width/32u;edx=packet_width%32u;
    c.push(0x396e65u,esi);
    store(c.memory,c.observe,0x396e66u,esi+4u,edi);
    store(c.memory,c.observe,0x396e69u,esi+0x10u,eax);
    store(c.memory,c.observe,0x396e6cu,esi+0x14u,edx);
    c.push(0x396e6fu,0x396e74u);c.owner(0x396e6fu,0x39bafcu,4u);
    if(u32(c.memory,esi+0x334u)==1u) {
        const auto rescale=u32(c.memory,esi+0x30u)?0x39a9fbu:0u;
        store(c.memory,c.observe,0x396e88u,esi+0x3ecu,rescale);
    } else store(c.memory,c.observe,0x396e90u,esi+0x3ecu,0x33c448u);
    store(c.memory,c.observe,0x396e9au,esi+0x3e8u,0u);
    store(c.memory,c.observe,0x396ea0u,esi+0x3f8u,0x396aecu);
    store(c.memory,c.observe,0x396eaau,esi+0x3fcu,0x39b4adu);
    eax=u32(c.memory,0x573240u)?0x39afd1u:0x39b2b1u;
    const auto channels=u16(c.memory,esi+0x58u);
    compare_flags(c.abi,channels,2u,2u);
    store(c.memory,c.observe,0x396ecbu,esi+0x400u,eax);
    store(c.memory,c.observe,0x396ed1u,esi+0x3f8u,0x3994e0u);
    if(channels==2u)store(c.memory,c.observe,0x396eddu,esi+0x3f8u,0x398b65u);
}

inline void configure(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x396bd0u,ebp);ebp=esp;
    c.push(0x396bd3u,ecx);c.push(0x396bd4u,ecx);eax=u32(memory,ebp+0xcu);
    c.push(0x396bd8u,ebx);c.push(0x396bd9u,esi);esi=u32(memory,ebp+8u);
    store(memory,observe,0x396bddu,esi+0x44u,eax);
    eax=u16(memory,ebp+0x24u);
    c.push(0x396be4u,edi);edi=1u;ebx=eax&1u;ecx=eax&0x20u;
    const auto channels=u16(memory,ebp+0x18u);
    compare_flags(abi,channels,2u,2u);
    store(memory,observe,0x396bf6u,esi+0x334u,ebx);
    store(memory,observe,0x396bfcu,esi+0x6cu,ecx);
    auto status=pcm_decoder::unsupported_format;
    if(channels && channels<=2u) {
        ecx=(eax>>1u)&1u;store(memory,observe,0x396c0bu,esi+0x64u,ecx);
        const bool subdivided=ecx && (eax&4u);
        store(memory,observe,0x396c1eu,esi+0x68u,unsigned(subdivided));
        const auto average_bytes=u32(memory,ebp+0x1cu);
        auto subframes=1u;
        if(subdivided) {
            const auto group=(eax>>3u)&3u;
            store(memory,observe,0x396c35u,esi+0x80u,group);
            const bool high=std::bit_cast<std::int32_t>(average_bytes)/std::int32_t(channels)>=4000;
            c.push(high?0x396c42u:0x396c4fu,high?8u:2u);subframes=c.pop()<<group;
            store(memory,observe,0x396c47u,esi+0x80u,subframes);
        } else store(memory,observe,0x396c53u,esi+0x80u,subframes);
        edi=u32(memory,ebp+0x10u);ecx=128u;
        const auto samples=std::bit_cast<std::int32_t>(edi);
        eax=std::uint32_t(samples/128);edx=std::uint32_t(samples%128);
        if(std::int32_t(subframes)>samples/128)store(memory,observe,0x396c6eu,esi+0x80u,eax);
        store(memory,observe,ebx?0x396c84u:0x396c78u,esi+0x340u,ebx?0x3ca3d70au:0x3d23d70au);
        const auto drm=u16(memory,ebp+0x28u);
        compare_flags(abi,drm,0u,2u);
        if(!drm && samples>=128 && u32(memory,ebp+0x14u)!=0u) {
            configure_geometry(c,fp,channels,average_bytes);
            c.push(0x396e0du,esi);c.push(0x396e0eu,0x396e13u);c.owner(0x396e0eu,0x3966b1u,4u);
            edi=0;compare_flags(abi,eax,0u);
            store(memory,observe,0x396e17u,ebp+0x18u,eax);
            status=eax;
            if(std::bit_cast<std::int32_t>(eax)>=0)finish_configuration(c,fp);
        } else store(memory,observe,0x396ee9u,ebp+0x18u,status);
    } else store(memory,observe,0x396ee9u,ebp+0x18u,status);
    eax=status;edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(memory,abi,36u);
}
} // namespace halo2::native_tu15_sound::pcm_configuration

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_configuration_kernels() {
    using namespace pcm_configuration;
    static constexpr Kernel entries[]{
        {0x396bd0u,configure,{0xf9u,0u,0xffu},true},
        {0x39bafcu,inverse_root_tables,{0xf9u,0u,0xffu},false},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
