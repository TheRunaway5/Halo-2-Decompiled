#pragma once

#include "audio/native_tu15_sound_pcm_decoder.hpp"

namespace halo2::native_tu15_sound::pcm_workspace {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;

inline void allocate(Call &c,std::uint32_t site) {
    c.push(site,site+5u);
    pcm_decoder::core_heap_thunk(c,true);
}

// The aligned allocation carries one byte of displacement before the
// returned pointer. 395247 consumes it to find the CRT allocation again.
inline void allocate_aligned(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0u);
    c.push(0x396678u,esi);
    esi=u32(c.memory,esp+0xcu);
    if(!esi || esi>255u || eax>0xffffffffu-esi)
        throw FormatError("PCM aligned backing requires a representable heap extent");
    eax+=esi;
    c.push(0x39667fu,eax);allocate(c,0x396680u);
    edx=eax;logic_flags(c.abi,edx,4u);
    if(edx) {
        ecx=std::bit_width(esi)-1u;
        eax=(edx+esi)&(0xffffffffu<<ecx);
        const auto displacement=eax-edx;
        low8(ecx,displacement);
        compare_flags(c.abi,eax&0xffu,edx&0xffu,1u);
        store8(c.memory,c.observe,0x3966aau,eax-1u,displacement);
    }
    esi=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void clear_buffer(Call &c,std::uint32_t bytes,std::uint32_t word_site,std::uint32_t byte_site) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edx=bytes;eax=0;
    for(;bytes>=4u;bytes-=4u,edi+=4u)store(c.memory,c.observe,word_site,edi,0u);
    logic_flags(c.abi,bytes,4u);
    for(;bytes;--bytes,++edi)store8(c.memory,c.observe,byte_site,edi,0u);
    ecx=0;
}

// 3966B1 owns the backing for channel descriptors, output/overlap,
// aligned spectra, band geometry and transforms. Each successful
// allocation is published before the next call so teardown can find it.
inline std::uint32_t allocate_buffers(Call &c,FP fp) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    constexpr auto out_of_memory=0x8007000eu;
    const auto channels=u16(c.memory,esi+0x58u);
    const auto transform_samples=u32(c.memory,esi+0x31cu);
    const auto bytes_per_sample=u32(c.memory,esi+0x5cu);
    const auto interleaved_samples=std::bit_cast<std::int32_t>(channels*transform_samples);
    ebx=std::uint32_t(interleaved_samples)*bytes_per_sample;
    ecx=channels*0x70u;
    c.push(0x3966d4u,8u);ebp=c.pop();
    eax=std::uint32_t(interleaved_samples/8);
    edx=std::uint32_t(interleaved_samples%8);
    c.push(0x3966dau,ecx);
    edi=channels*bytes_per_sample+eax;
    allocate(c,0x3966ddu);
    logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x3966e4u,esi+0x3a0u,eax);
    if(!eax)return out_of_memory;

    ebx+=edi;
    c.push(0x3966f2u,ebx);allocate(c,0x3966f3u);
    edi=eax;logic_flags(c.abi,edi,4u);
    store(c.memory,c.observe,0x3966fcu,esi+0x3b4u,edi);
    if(!edi)return out_of_memory;
    clear_buffer(c,ebx,0x396711u,0x396718u);
    const auto spectrum_bytes=channels*u32(c.memory,esi+0x60u)*4u;
    eax=spectrum_bytes;
    c.push(0x396722u,32u);c.push(0x396727u,eax);
    c.push(0x396728u,0x39672du);c.owner(0x396728u,0x396674u,8u);
    edi=eax;logic_flags(c.abi,edi,4u);
    store(c.memory,c.observe,0x396731u,esi+0x3a4u,edi);
    if(!edi)return out_of_memory;
    clear_buffer(c,spectrum_bytes,0x39674fu,0x396756u);

    eax=u32(c.memory,esi+0x90u)*4u;
    c.push(0x396761u,eax);allocate(c,0x396762u);
    logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x396769u,esi+0x3acu,eax);
    if(!eax)return out_of_memory;
    eax=u32(c.memory,esi+0x90u)*0x68u;
    c.push(0x39677eu,eax);allocate(c,0x39677fu);
    logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x396786u,esi+0x3b0u,eax);
    if(!eax)return out_of_memory;
    c.push(0x39678eu,esi);c.push(0x39678fu,0x396794u);c.owner(0x39678fu,0x395635u,4u);
    eax=channels*u32(c.memory,esi+0x350u)*4u;
    c.push(0x3967a2u,eax);allocate(c,0x3967a3u);
    logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x3967aau,esi+0x3a8u,eax);
    if(!eax)return out_of_memory;

    const auto version=u32(c.memory,esi+0x44u);
    compare_flags(c.abi,version,1u);
    if(version==1u) {
        Floating floating(c.abi,fp);
        std::array<std::byte,8> literal;
        c.memory.read(0x46a408u,literal);
        const auto numerator=std::bit_cast<double>(literal);
        const auto samples=u32(c.memory,esi+0x60u);
        float normalization;std::uint16_t x87_status;
        asm volatile("fildl %2\n\tfdivrl %3\n\tfsqrt\n\tfstps %0\n\tfnstsw %1"
            :"=m"(normalization),"=m"(x87_status):"m"(samples),"m"(numerator):"st");
        c.abi.x87_status=std::uint16_t((c.abi.x87_status&~0x200u)|(x87_status&0x200u));
        store(c.memory,c.observe,0x3967c3u,esi+0x34cu,std::bit_cast<std::uint32_t>(normalization));
    }
    c.push(0x3967c9u,esi);c.push(0x3967cau,0x3967cfu);c.owner(0x3967cau,0x39a5e7u,4u);
    ebx=eax;logic_flags(c.abi,ebx,4u);
    if(std::bit_cast<std::int32_t>(ebx)<0)return ebx;
    const auto shared=u32(c.memory,esi+0x334u);
    compare_flags(c.abi,shared,0u);
    if(!shared) {
        edi=esi+0x3e4u;
        const auto existing=u32(c.memory,edi);
        compare_flags(c.abi,existing,0u);
        if(!existing) {
            eax=channels*u32(c.memory,esi+0x60u)*4u;
            c.push(0x3967f4u,eax);allocate(c,0x3967f5u);
            logic_flags(c.abi,eax,4u);
            store(c.memory,c.observe,0x3967fcu,edi,eax);
            if(!eax)return out_of_memory;
        }
    }
    eax=0x3a32a8u;
    store(c.memory,c.observe,0x39680cu,esi+0x410u,0x3a12a8u);
    store(c.memory,c.observe,0x396816u,esi+0x414u,eax);
    store(c.memory,c.observe,0x39681cu,esi+0x418u,0x3a42a8u);
    store(c.memory,c.observe,0x396826u,esi+0x41cu,0x3a4aa8u);
    store(c.memory,c.observe,0x396830u,esi+0x420u,0x3a4ea8u);
    store(c.memory,c.observe,0x39683au,esi+0x424u,0x3a50a8u);
    store(c.memory,c.observe,0x396844u,esi+0x42cu,eax);
    return ebx;
}

inline void initialize_buffers(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x3966b1u,ebx);c.push(0x3966b2u,ebp);c.push(0x3966b3u,esi);
    esi=u32(memory,esp+0x10u);c.push(0x3966c5u,edi);
    const auto result=allocate_buffers(c,fp);
    edi=c.pop();esi=c.pop();ebp=c.pop();eax=result;ebx=c.pop();pop_return(memory,abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_workspace

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_workspace_kernels() {
    using namespace pcm_workspace;
    static constexpr Kernel entries[]{
        {0x396674u,source_eligibility::run<allocate_aligned>,{0xf9u,0u,0xffu},true},
        {0x3966b1u,initialize_buffers,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
