#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_driver {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using pcm_bits::signed_word;

constexpr std::uint32_t packet_pending=0x8000000au;
constexpr std::uint32_t codec_object=0x48b8e8u,buffer_pair_bytes=0x20000u;

// Original 2B7EE0 takes its pair of 64 KiB buffers from the high end of
// the selected arena and protects that exact range before publication.
inline void allocate_buffers(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=u32(c.memory,0x4f2cf0u);
    edx=0x4f2d10u+ecx*4u;
    eax=u32(c.memory,edx);
    c.push(0x2b7ef4u,ebx);ebx=u32(c.memory,0x4f2cfcu+ecx*4u);
    c.push(0x2b7efcu,esi);eax-=buffer_pair_bytes;esi=0;
    compare_flags(c.abi,eax,ebx);
    if(signed_word(eax)>=signed_word(ebx)) {
        logic_flags(c.abi,eax,4u);
        store(c.memory,c.observe,0x2b7f0au,edx,eax);esi=eax;
        if(eax) {
            eax|=0x80000000u;esi=eax;logic_flags(c.abi,eax,4u);
            c.push(0x2b7f19u,4u);c.push(0x2b7f1bu,buffer_pair_bytes);
            c.push(0x2b7f20u,esi);c.push(0x2b7f21u,0x2b7f26u);
            c.owner(0x2b7f21u,0x2db4cau,12u);
        }
    }
    store(c.memory,c.observe,0x2b7f26u,edi+0x14u,esi);
    eax=edi+0x18u;ecx=0;logic_flags(c.abi,ecx,4u);
    store(c.memory,c.observe,0x2b7f2eu,eax,ecx);esi=c.pop();
    store(c.memory,c.observe,0x2b7f31u,eax+4u,ecx);ebx=c.pop();
    pop_return(c.memory,c.abi);
}

inline void initialize_buffers(Call &c) {
    const auto mode=argument(c.memory,c.abi,0);
    compare_flags(c.abi,mode,1u);
    if(mode==1u) {
        auto &edi=c.abi.gp[7];
        c.push(0x2255d7u,edi);edi=codec_object;
        c.push(0x2255ddu,0x2255e2u);allocate_buffers(c);
        edi=c.pop();
    }
    pop_return(c.memory,c.abi,4u);
}

inline void forget_buffers(Call &c) {
    auto &eax=c.abi.gp[0];
    eax=u32(c.memory,codec_object+0x14u);logic_flags(c.abi,eax,4u);
    if(eax)store(c.memory,c.observe,0x2255f9u,codec_object+0x14u,0u);
    pop_return(c.memory,c.abi);
}

inline std::int8_t signed_queue_field(std::uint32_t byte,unsigned shift) {
    return std::int8_t(std::bit_cast<std::int8_t>(std::uint8_t(byte<<shift))>>5u);
}

// The decoder reports its completed byte count through the packet's
// stack-resident cell. The local XMEDIAPACKET is rebuilt on every read.
inline bool read_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto frame=esp;
    ecx=u32(c.memory,edi+0x10u);eax=ebx+esi;
    store(c.memory,c.observe,0x2b8006u,frame+0x2cu,eax);
    store(c.memory,c.observe,0x2b800au,frame+0x38u,edx);
    store(c.memory,c.observe,0x2b800eu,frame+0x3cu,edx);
    store(c.memory,c.observe,0x2b8012u,frame+0x40u,edx);
    edx=frame+0x2cu;eax=frame+0x14u;
    c.push(0x2b801eu,edx);
    Flags flags;
    ecx=flags.minus(ecx,esi,4u);c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    store(c.memory,c.observe,0x2b8021u,frame+0x34u,eax);
    eax=u32(c.memory,ebp);c.push(0x2b8028u,0u);
    store(c.memory,c.observe,0x2b802au,frame+0x30u,ecx);
    ecx=u32(c.memory,eax);c.push(0x2b8030u,eax);
    c.push(0x2b8031u,0x2b8034u);c.owner(0x2b8031u,u32(c.memory,ecx+0x10u),12u);
    logic_flags(c.abi,eax,4u);
    if(signed_word(eax)<0)return false;
    eax=u32(c.memory,frame+0x14u);
    store(c.memory,c.observe,0x2b803cu,edi+0xcu,u32(c.memory,edi+0xcu)+eax);
    ecx=u32(c.memory,frame+0x30u);esi+=eax;
    compare_flags(c.abi,eax,ecx);
    if(eax<ecx) {
        c.push(0x2b8049u,0x2b804eu);c.owner(0x2b8049u,0x2b7e80u,0u);
        store(c.memory,c.observe,0x2b804eu,edi+0xcu,0u);
    }
    return true;
}

inline bool reopen_for_next_chunk(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto frame=esp,stream=u32(c.memory,frame+0x48u);
    eax=stream;
    const auto flags=u8(c.memory,stream+2u);low8(eax,flags);
    const auto attached=signed_queue_field(flags,2u),queued=signed_queue_field(flags,5u);
    low8(ecx,std::uint8_t(attached));low8(edx,std::uint8_t(queued));
    compare_flags(c.abi,ecx,edx,1u);
    if(attached>=queued)return false;
    logic_flags(c.abi,ecx&0xffu);
    if(attached)return false;
    edx=stream;
    const auto updated=(flags&0xc7u)|((flags+8u)&0x38u);
    c.push(0x2b808bu,ebp);
    low8(ecx,updated);logic_flags(c.abi,updated);
    eax=frame+0x18u;
    c.push(0x2b8092u,eax);c.push(0x2b8093u,1u);
    c.push(0x2b8095u,edi);c.push(0x2b8096u,0x2b81a0u);
    store8(c.memory,c.observe,0x2b809bu,edx+2u,ecx);
    c.push(0x2b809eu,0x2b80a3u);c.owner(0x2b809eu,0x391f11u,20u);
    const auto capacity=u32(c.memory,edi+0x10u);
    compare_flags(c.abi,esi,capacity);
    return esi<capacity;
}

// 2B7FA0 fills one of the codec's two 64 KiB packet buffers. A short
// read detaches the exhausted media object before a queued chunk can reopen it.
inline void produce(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    esp-=0x34u;
    c.push(0x2b7fa3u,ebp);c.push(0x2b7fa4u,esi);c.push(0x2b7fa5u,edi);
    low8(eax,0u);edx=0;edi=ecx;ebp=0;
    const auto slot=esp+0xcu;
    store(c.memory,c.observe,0x2b7faeu,slot,ebp);
    ecx=edi+0x18u;
    const auto pending=[&]{
        const auto status=u32(c.memory,ecx);compare_flags(c.abi,status,packet_pending);
        return status==packet_pending;
    };
    while(pending()) {
        ++ebp;ecx+=4u;
        if(ebp==2u)break;
    }
    if(ebp==2u) {
        edi=c.pop();esi=c.pop();
        store(c.memory,c.observe,0x2b7fc8u,esp+4u,ebp);
        ebp=c.pop();
    } else {
        compare_flags(c.abi,ebp,0xffffffffu);
        store(c.memory,c.observe,0x2b7fd6u,slot,ebp);
        ecx=u32(c.memory,edi+0x14u);eax=u32(c.memory,edi+0x10u);
        c.push(0x2b7fe6u,ebx);ebx=(ebp<<16u)+ecx;esi=0;
        compare_flags(c.abi,eax,edx);
        if(eax>edx) {
            ebp=edi+8u;
            do {
                if(!read_packet(c))break;
                if(!reopen_for_next_chunk(c))break;
                edx=0;
            }while(true);
            ebp=u32(c.memory,slot);edx=0;
        }
        low8(eax,unsigned(esi>edx));logic_flags(c.abi,eax&0xffu);
        if(eax&0xffu) {
            ecx=u32(c.memory,esp+0x4cu);
            store(c.memory,c.observe,0x2b80bfu,ecx+4u,esi);
            esi=edi+ebp*4u+0x18u;
            store(c.memory,c.observe,0x2b80c6u,ecx,ebx);
            store(c.memory,c.observe,0x2b80c8u,ecx+8u,edx);
            store(c.memory,c.observe,0x2b80cbu,ecx+12u,esi);
            store(c.memory,c.observe,0x2b80ceu,ecx+16u,edx);
            store(c.memory,c.observe,0x2b80d1u,ecx+20u,edx);
        }
        ebx=c.pop();edi=c.pop();esi=c.pop();ebp=c.pop();
    }
    Flags flags;esp=flags.plus(esp,0x34u,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    pop_return(c.memory,c.abi,8u);
}

inline void submitted(Call &c) {
    auto &eax=c.abi.gp[0];
    eax=argument(c.memory,c.abi,0u);
    store(c.memory,c.observe,0x2b80e4u,eax+0x2cu,0u);
    pop_return(c.memory,c.abi,8u);
}

inline void can_produce(Call &c) {
    auto &eax=c.abi.gp[0];
    eax=u32(c.memory,c.abi.gp[1]+8u);logic_flags(c.abi,eax,4u);
    if(eax) {
        low8(eax,argument(c.memory,c.abi,1u));logic_flags(c.abi,eax&0xffu);
        if(!(eax&0xffu)) {
            eax=1u;
            pop_return(c.memory,c.abi,8u);
            return;
        }
    }
    eax=0;logic_flags(c.abi,eax,4u);
    pop_return(c.memory,c.abi,8u);
}
} // namespace halo2::native_tu15_sound::pcm_driver

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_driver_kernels() {
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x2255d0u,run<pcm_driver::initialize_buffers>,{0xffu,0u,0xffu},true},
        {0x2255f0u,run<pcm_driver::forget_buffers>,{0xffu,0u,0xffu}},
        {0x2b7ee0u,run<pcm_driver::allocate_buffers>,{0xffu,0u,0xffu},true},
        {0x2b7fa0u,run<pcm_driver::produce>,{0xffu,0u,0xffu},true},
        {0x2b80e0u,run<pcm_driver::submitted>},
        {0x2b8100u,run<pcm_driver::can_produce>},
    };
    return entries;
}
}
