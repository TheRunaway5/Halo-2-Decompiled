#pragma once

#include "audio/native_tu15_sound_eligibility.hpp"

namespace halo2::native_tu15_sound {
namespace pcm_media_release {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;

constexpr std::uint32_t media_vtable=0x42125cu;

// The callback media object waits for its submitted list to drain. Each
// sleep is a platform call and the original list is re-read after it returns.
inline void wait_for_submitted_packets(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3914c4u,esi);
    esi=ecx+0xb4u;
    for(;;) {
        const auto first=u32(c.memory,esi);
        compare_flags(c.abi,first,esi);
        if(first==esi)break;
        c.push(0x3914cdu,5u);
        c.push(0x3914cfu,0x3914d4u);
        c.owner(0x3914cfu,0x2e04a4u,4u);
    }
    esi=c.pop();
    pop_return(c.memory,c.abi);
}

// The destructor signals the worker, waits, releases decoder and packet
// backing, then closes only the handles this object owns.
inline void destroy(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3919e0u,esi);
    esi=ecx;
    store(c.memory,c.observe,0x3919e3u,esi,media_vtable);
    c.push(0x3919e9u,0x3919eeu);
    wait_for_submitted_packets(c);

    eax=u32(c.memory,esi+0x5cu);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x3919f5u,eax);
        c.push(0x3919f6u,0x3919fbu);
        c.owner(0x3919f6u,0x2e0249u,4u);
    }
    eax=u32(c.memory,esi+0x98u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x391a05u,0xffffffffu);
        c.push(0x391a07u,eax);
        c.push(0x391a08u,0x391a0du);
        c.owner(0x391a08u,0x2e0478u,8u);
    }
    eax=esi+0x34u;
    const auto decoder=u32(c.memory,eax);
    compare_flags(c.abi,decoder,0u);
    if(decoder) {
        c.push(0x391a15u,eax);
        c.push(0x391a16u,0x391a1bu);
        c.owner(0x391a16u,0x3920d7u,4u);
    }
    eax=u32(c.memory,esi+0x38u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x391a22u,0x64820002u);
        c.push(0x391a27u,eax);
        c.push(0x391a28u,0x391a2du);
        c.owner(0x391a28u,0x122c0u,8u);
    }
    eax=u32(c.memory,esi+0x3cu);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x391a34u,0x64820003u);
        c.push(0x391a39u,eax);
        c.push(0x391a3au,0x391a3fu);
        c.owner(0x391a3au,0x122c0u,8u);
    }
    eax=u32(c.memory,esi+0x60u);
    compare_flags(c.abi,eax,0xffffffffu);
    if(eax!=0xffffffffu) {
        const auto borrowed=u32(c.memory,esi+0xbcu);
        compare_flags(c.abi,borrowed,0u);
        if(!borrowed) {
            c.push(0x391a50u,eax);
            c.push(0x391a51u,0x391a56u);
            c.owner(0x391a51u,0x2dbe2au,4u);
        }
    }
    for(const auto [offset,push,invoke]:std::array{
        std::array{0x5cu,0x391a5du,0x391a5eu},
        std::array{0x74u,0x391a6au,0x391a6bu},
        std::array{0x50u,0x391a77u,0x391a78u},
    }) {
        eax=u32(c.memory,esi+offset);
        logic_flags(c.abi,eax,4u);
        if(eax) {
            c.push(push,eax);
            c.push(invoke,invoke+5u);
            c.owner(invoke,0x2dbe2au,4u);
        }
    }
    esi=u32(c.memory,esi+0x54u);
    logic_flags(c.abi,esi,4u);
    if(esi) {
        c.push(0x391a84u,esi);
        c.push(0x391a85u,0x391a8au);
        c.owner(0x391a85u,0x2dbe2au,4u);
    }
    esi=c.pop();
    pop_return(c.memory,c.abi);
}

inline void deleting_destructor(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391b0bu,esi);
    esi=ecx;
    c.push(0x391b0eu,0x391b13u);
    destroy(c);
    const auto delete_backing=u8(c.memory,esp+8u)&1u;
    logic_flags(c.abi,delete_backing);
    if(delete_backing) {
        c.push(0x391b1au,0x6482a000u);
        c.push(0x391b1fu,esi);
        c.push(0x391b20u,0x391b25u);
        c.owner(0x391b20u,0x122c0u,8u);
    }
    eax=esi;
    esi=c.pop();
    pop_return(c.memory,c.abi,4u);
}

// The factory publishes this Release method at 421260. The old count
// returned by XADD is decremented again for the return/destruction check.
inline void release(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391d94u,ebp);
    ebp=esp;
    edx=u32(c.memory,ebp+8u);
    eax=edx+0x9cu;
    c.push(0x391da0u,esi);
    store(c.memory,c.observe,0x391da1u,ebp+8u,eax);
    ecx=u32(c.memory,ebp+8u);
    eax=u32(c.memory,ecx);
    esi=eax-1u;
    store(c.memory,c.observe,0x391dacu,ecx,esi);
    eax=esi;
    logic_flags(c.abi,esi,4u);
    if(!esi) {
        logic_flags(c.abi,edx,4u);
        if(edx) {
            c.push(0x391dbau,1u);
            ecx=edx;
            c.push(0x391dbeu,0x391dc3u);
            deleting_destructor(c);
        }
    }
    eax=esi;
    esi=c.pop();
    ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}
} // namespace pcm_media_release

inline std::span<const Kernel> pcm_media_release_kernels() {
    using namespace pcm_media_release;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x3914c4u,run<wait_for_submitted_packets>,{0xf9u,0u,0u},true},
        {0x3919e0u,run<destroy>,{0xf8u,0u,0u},true},
        {0x391b0bu,run<deleting_destructor>,{0xf9u,0u,0u},true},
        {0x391d94u,run<pcm_media_release::release>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
