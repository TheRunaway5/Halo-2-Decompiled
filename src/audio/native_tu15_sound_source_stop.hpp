#pragma once

#include "audio/native_tu15_sound_eligibility.hpp"

namespace halo2::native_tu15_sound {
namespace source_stop {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;
using source_eligibility::source_pool;
using source_eligibility::source_stride;
using source_eligibility::sound_state;

constexpr std::uint32_t static_voices=0x4f2c48u, shared_voices=0x50ebecu;
constexpr std::uint32_t driver=0x52d674u, none=0xffffffffu;

inline std::uint32_t device_slot_word(const M &memory,std::uint32_t index,std::uint32_t offset) {
    return u32(memory,sound_state)+offset+std::uint32_t(std::bit_cast<std::int32_t>(index)>>5u)*4u;
}

// 2B81C0 owns the stop sequence. The retained buffer, stream and status
// output belong to their platform dispatchers. Publish the stopped bit only
// after all of those dispatchers have returned.
inline void stop_driver_stream(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x2b81c0u,ecx);
    const auto state=u8(c.memory,esi+1u)&7u;
    logic_flags(c.abi,state);
    if(state) {
        eax=u32(c.memory,esi+0x24u);
        ecx=u32(c.memory,eax);
        edx=esp;
        c.push(0x2b81cfu,edx);
        c.push(0x2b81d0u,eax);
        const auto status_method=u32(c.memory,ecx+0xcu);
        c.push(0x2b81d1u,0x2b81d4u);
        c.owner(0x2b81d1u,status_method,8u);
        const auto stop_required=u32(c.memory,esp)&0x20000u;
        logic_flags(c.abi,stop_required,4u);
        if(stop_required) {
            eax=u32(c.memory,esi+0x24u);
            c.push(0x2b81e0u,0u);
            c.push(0x2b81e2u,eax);
            c.push(0x2b81e3u,0x2b81e8u);
            c.owner(0x2b81e3u,0x385902u,8u);
        }
        ecx=u32(c.memory,esi+0x24u);
        c.push(0x2b81ebu,3u);
        c.push(0x2b81edu,0u);
        c.push(0x2b81efu,0u);
        c.push(0x2b81f1u,ecx);
        c.push(0x2b81f2u,0x2b81f7u);
        c.owner(0x2b81f2u,0x385907u,16u);
        ecx=u32(c.memory,esi+0x30u);
        edx=u32(c.memory,ecx);
        const auto flush_method=u32(c.memory,edx+0x1cu);
        c.push(0x2b81fcu,0x2b81ffu);
        if(flush_method==0x31d400u)pop_return(c.memory,c.abi);
        else c.owner(0x2b81fcu,flush_method,0u);
        const auto stopped=u8(c.memory,esi+3u)|4u;
        store8(c.memory,c.observe,0x2b81ffu,esi+3u,stopped);
        logic_flags(c.abi,stopped);
    }
    ecx=c.pop();
    pop_return(c.memory,c.abi);
}

// PCM first releases its buffer, whose callback may replace the attached
// driver row. Drop the remaining queue pins from the row after it returns.
inline void flush_pcm_buffer(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,edi+8u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        ecx=u32(c.memory,eax);
        c.push(0x2b7e89u,eax);
        const auto release=u32(c.memory,ecx+4u);
        c.push(0x2b7e8au,0x2b7e8du);
        c.owner(0x2b7e8au,release,4u);
        ecx=u32(c.memory,edi+4u);
        store(c.memory,c.observe,0x2b7e90u,edi+8u,0u);
        low8(eax,u8(c.memory,ecx+2u));
        const auto flags=(eax&0xc7u)|((eax<<3u)&0x38u);
        low8(edx,flags);
        store8(c.memory,c.observe,0x2b7ea9u,ecx+2u,flags);
        eax=u32(c.memory,edi+4u);
        low8(ecx,u8(c.memory,eax+2u)<<5u);
        auto count=std::bit_cast<std::int8_t>(std::uint8_t(ecx));
        logic_flags(c.abi,std::uint8_t(count));
        if(count>0) {
            c.push(0x2b7eb9u,esi);
            do {
                esi=u32(c.memory,edi+4u);
                edx=u32(c.memory,esi+0x1cu);
                c.push(0x2b7ec6u,0x2b7ecbu);
                c.owner(0x2b7ec6u,0x2b82a0u,0u);
                edx=u32(c.memory,edi+4u);
                low8(eax,u8(c.memory,edx+2u)<<5u);
                count=std::bit_cast<std::int8_t>(std::uint8_t(eax));
                logic_flags(c.abi,std::uint8_t(count));
            } while(count>0);
            esi=c.pop();
        }
    }
    pop_return(c.memory,c.abi);
}

inline void flush_pcm_codec(Call &c) {
    auto &edi=c.abi.gp[7];
    c.push(0x2b80f0u,edi);
    edi=c.abi.gp[1];
    c.push(0x2b80f3u,0x2b80f8u);
    flush_pcm_buffer(c);
    edi=c.pop();
    pop_return(c.memory,c.abi);
}

// The SDK status word comes from the retained packet list and flags. The
// first bit reports an available entry. Flags 0x0444 determine the source
// stop decision when the low state is 3.
inline void query_stream_status(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edx=u16(c.memory,ecx+0x12u);
    const auto free_packets=ecx+0xb0u;
    ecx=unsigned(u32(c.memory,free_packets)!=free_packets);
    eax=u32(c.memory,esp+4u);
    store(c.memory,c.observe,0x389689u,eax,ecx);
    const auto add_status_byte=[&](std::uint32_t site,std::uint8_t bits) {
        store8(c.memory,c.observe,site,eax+2u,u8(c.memory,eax+2u)|bits);
    };
    if(edx&0x2000u)add_status_byte(0x38968du,8u);
    ecx=edx&3u;
    if(ecx==3u) {
        if(edx&0x444u) {
            add_status_byte(0x3896a2u,2u);
            ecx=u32(c.memory,eax);
            if(edx&0x400u) {
                ecx|=0x40000u;
                store(c.memory,c.observe,0x3896b3u,eax,ecx);
            }
        } else add_status_byte(0x3896c2u,1u);
    } else {
        ecx=0x8001u;
        edx&=ecx;
        if(edx==ecx)add_status_byte(0x3896c2u,1u);
    }
    eax=0;
    logic_flags(c.abi,eax,4u);
    pop_return(c.memory,c.abi,4u);
}

// The 383F7E helper enters the real SDK exclusion only at passive level.
inline void acquire_sdk_exclusion(Call &c) {
    auto &eax=c.abi.gp[0];
    eax=u8(c.memory,c.abi.fs_base+0x24u);
    logic_flags(c.abi,eax);
    const bool passive=eax==0u;
    if(passive) {
        c.push(0x383f8du,0x390bf8u);
        const auto acquire=u32(c.memory,0x41b680u);
        c.push(0x383f92u,0x383f98u);
        c.owner(0x383f92u,acquire,4u);
    }
    eax=unsigned(passive);
    logic_flags(c.abi,eax,4u);
    pop_return(c.memory,c.abi);
}

inline void release_sdk_exclusion(Call &c,std::uint32_t push,std::uint32_t invoke) {
    c.push(push,0x390bf8u);
    const auto release=u32(c.memory,0x41b67cu);
    c.push(invoke,invoke+6u);
    c.owner(invoke,release,4u);
}

// SDK stream GetStatus keeps the native SDK exclusion protocol, including
// its separate lock release on the disabled-device return.
inline void sdk_stream_status(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x384db4u,esi);
    c.push(0x384db5u,0x384dbau);
    acquire_sdk_exclusion(c);
    const auto disabled=u32(c.memory,0x390becu);
    compare_flags(c.abi,disabled,0u);
    esi=eax&0xffu;
    if(!disabled) {
        eax=u32(c.memory,esp+8u);
        ecx=u32(c.memory,eax+0x24u);
        c.push(0x384de3u,edi);
        c.push(0x384de4u,u32(c.memory,esp+0x10u));
        c.push(0x384de8u,0x384dedu);
        query_stream_status(c);
        edi=eax;
    }
    logic_flags(c.abi,esi,4u);
    if(esi)release_sdk_exclusion(c,disabled?0x384dcau:0x384df3u,disabled?0x384dcfu:0x384df8u);
    if(disabled)eax=0x80004005u;
    else {eax=edi;edi=c.pop();}
    esi=c.pop();
    pop_return(c.memory,c.abi,8u);
}

// 224A60 releases the actual shared voice. Only the last reference owns
// bitmap publication and final datum deletion.
inline void release_shared_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    compare_flags(c.abi,eax,none);
    if(eax!=none) {
        edx=u32(c.memory,shared_voices);
        const auto offset=(eax&0xffffu)*0x6cu;
        c.push(0x224a76u,esi);
        ecx=u32(c.memory,edx+0x44u)+offset;
        store16(c.memory,c.observe,0x224a7au,ecx+0xau,u16(c.memory,ecx+0xau)-1u);
        const auto references=u16(c.memory,ecx+0xau);
        compare_flags(c.abi,references,0u,2u);
        if(!references) {
            const auto index=u16(c.memory,ecx+2u);
            low16(ecx,index);
            compare_flags(c.abi,index,0xffffu,2u);
            if(index!=0xffffu) {
                ecx=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(index))));
                c.push(0x224a92u,edi);
                esi=device_slot_word(c.memory,ecx,0x70u);
                edi=~(1u<<(index&31u));
                ecx=u32(c.memory,esi)&edi;
                logic_flags(c.abi,ecx,4u);
                store(c.memory,c.observe,0x224ab2u,esi,ecx);
                edi=c.pop();
            }
            esi=c.pop();
            c.owner(0x224ab6u,0x16e8a0u,0u,true);
            return;
        }
        esi=c.pop();
    }
    pop_return(c.memory,c.abi);
}

// The two static-slot chunk references use separate selectors and are
// unpinned in reverse publication order. Keep the cache owner captured
// before the first slot store, as in the source routine.
inline void release_static_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=u32(c.memory,static_voices);
    edx=u32(c.memory,0x50ebdcu);
    c.push(0x12d0ecu,ebx);
    const auto slot=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(eax))));
    c.push(0x12d0f0u,esi);
    c.push(0x12d0f4u,edi);
    edi=ecx+slot*0x24u;
    eax=u32(c.memory,edi+0x20u);
    ecx=u32(c.memory,sound_gestalt);
    ebx=0u;
    store(c.memory,c.observe,0x12d105u,edi,none);
    if(eax) {
        const auto chunk=s16(c.memory,eax+0xcu)+s16(c.memory,edi+0x1au);
        const auto chunks=u32(c.memory,ecx+0x44u);
        const auto datum=u32(c.memory,chunks+chunk*12u+8u);
        esi=u32(c.memory,edx+0x44u);
        eax=esi+(datum&0xffffu)*16u;
        store8(c.memory,c.observe,0x12d12eu,eax+4u,u8(c.memory,eax+4u)-1u);
        store(c.memory,c.observe,0x12d131u,edi+0x20u,0u);
    }
    eax=u32(c.memory,edi+0x1cu);
    if(eax) {
        const auto first=s16(c.memory,eax+0xcu);
        const auto selected=s16(c.memory,edi+0x18u);
        ecx=u32(c.memory,ecx+0x44u);
        esi=u32(c.memory,edx+0x44u);
        eax=(u32(c.memory,ecx+(first+selected)*12u+8u)&0xffffu)*16u;
        low8(ecx,u8(c.memory,eax+esi+4u));
        eax+=esi;
        low8(ecx,ecx-1u);
        store8(c.memory,c.observe,0x12d162u,eax+4u,ecx);
        store(c.memory,c.observe,0x12d165u,edi+0x1cu,0u);
    }
    const auto stream=std::uint16_t(u16(c.memory,edi+0xcu));
    low16(eax,stream);
    compare_flags(c.abi,stream,0xffffu,2u);
    if(stream!=0xffffu) {
        const auto signed_stream=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(stream)));
        eax=u32(c.memory,driver);
        edx=signed_stream*0x34u;
        esi=eax+edx+0xcu;
        c.abi.eflags&=~0x801u; // The signed 16-bit index times 0x34 cannot overflow.
        c.push(0x12d181u,0x12d186u);
        c.owner(0x12d181u,0x2b81c0u,0u);
        const auto retained=s16(c.memory,edi+0xcu);
        eax=device_slot_word(c.memory,retained,0x60u);
        edx=~(1u<<(retained&31u));
        ecx=u32(c.memory,eax)&edx;
        logic_flags(c.abi,ecx,4u);
        store(c.memory,c.observe,0x12d1a8u,eax,ecx);
    }
    eax=u32(c.memory,edi+4u);
    compare_flags(c.abi,eax,none);
    if(eax!=none) {
        c.push(0x12d1b2u,0x12d1b7u);
        c.owner(0x12d1b2u,0x224a60u,0u);
    }
    store8(c.memory,c.observe,0x12d1b7u,edi+0xau,ebx);
    store8(c.memory,c.observe,0x12d1bau,edi+0xbu,ebx);
    store8(c.memory,c.observe,0x12d1bdu,edi+9u,ebx);
    store16(c.memory,c.observe,0x12d1c0u,edi+0xcu,0xffffu);
    store16(c.memory,c.observe,0x12d1c6u,edi+0xeu,0xffffu);
    store(c.memory,c.observe,0x12d1ccu,edi+4u,none);
    edi=c.pop();esi=c.pop();ebx=c.pop();
    pop_return(c.memory,c.abi);
}

// 129E30 hands each retained object to its actual owner. The descriptor can
// change the source pool before the final retirement lookup.
inline void retire_source(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x129e30u,esi);
    c.push(0x129e31u,edi);
    edi=eax;
    eax=u32(c.memory,source_pool);
    edx=u32(c.memory,eax+0x44u);
    esi=edx+(edi&0xffffu)*source_stride;
    eax=u16(c.memory,esi+0xacu);
    compare_flags(c.abi,eax,0xffffu,2u);
    if(eax!=0xffffu) {
        c.push(0x129e5bu,0x129e60u);
        c.owner(0x129e5bu,0x12d0e0u,0u);
        store16(c.memory,c.observe,0x129e60u,esi+0xacu,0xffffu);
    }
    ecx=esi;
    c.push(0x129e6bu,0x129e70u);
    c.owner(0x129e6bu,0x129470u,0u);
    eax=u32(c.memory,esi+0x14u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        eax=u32(c.memory,eax+0x10u);
        logic_flags(c.abi,eax,4u);
        if(eax) {
            ecx=u32(c.memory,esp+0xcu);
            edx=u32(c.memory,esi+0x10u);
            c.push(0x129e85u,ecx);
            c.push(0x129e86u,edi);
            c.push(0x129e87u,edx);
            c.push(0x129e88u,0x129e8au);
            c.owner(0x129e88u,eax,12u);
        }
    }
    c.push(0x129e8au,0x129e8fu);
    c.owner(0x129e8au,0x129ea0u,0u);
    edi=c.pop();esi=c.pop();
    pop_return(c.memory,c.abi,4u);
}
} // namespace source_stop

inline std::span<const Kernel> source_stop_kernels() {
    using namespace source_stop;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x129e30u,run<retire_source>,{0xf8u,0u,0u},true},
        {0x12d0e0u,run<release_static_voice>,{0xf8u,0u,0u},true},
        {0x224a60u,run<release_shared_voice>,{0xf8u,0u,0u},true},
        {0x2b81c0u,run<stop_driver_stream>,{0xf8u,0u,0u},true},
        {0x2b7e80u,run<flush_pcm_buffer>,{0xf8u,0u,0u},true},
        {0x2b80f0u,run<flush_pcm_codec>,{0xf8u,0u,0u},true},
        {0x389671u,run<query_stream_status>,{0xffu,0u,0xffu}},
        {0x384db4u,run<sdk_stream_status>,{0xf8u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
