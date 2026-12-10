#pragma once

#include "audio/native_tu15_sound_sdk_arena.hpp"

namespace halo2::native_tu15_sound::sdk_heap {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using sdk_packet_dma::save_flags;

// All callers below use the source's forward, zero-valued REP stores.
inline void clear_extent(Call &c,std::uint32_t site,unsigned width) {
    auto &count=c.abi.gp[1], &destination=c.abi.gp[7];
    c.visit(site);
    const auto stride=c.abi.eflags&0x400u?0u-width:width;
    while(count) {
        store_bytes(c.memory,c.observe,site,destination,0u,width);
        destination+=stride;
        --count;
        c.visit(site);
    }
}

inline void allocate_raw_pool(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38796cu);c.push(0x38796cu,esi);
    c.visit(0x38796du);c.push(0x38796du,u32(c.memory,esp+8u));
    c.visit(0x387971u);c.push(0x387971u,u32(c.memory,esp+0x10u));
    c.visit(0x387975u);c.push(0x387975u,0x38797bu);c.owner(0x387975u,u32(c.memory,0x41b79cu),8u);
    c.visit(0x38797bu);esi=eax;
    c.visit(0x38797du);logic_flags(c.abi,esi,4u);
    c.visit(0x38797fu);
    if(esi) {
        c.visit(0x387981u);c.push(0x387981u,esi);
        c.visit(0x387982u);c.push(0x387982u,0x387988u);c.owner(0x387982u,u32(c.memory,0x41b7ecu),4u);
        c.visit(0x387988u);edx=u32(c.memory,0x3912a4u);
        c.visit(0x38798eu);const auto used=flags.plus(u32(c.memory,edx),eax,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x38798eu,edx,used);
        c.visit(0x387990u);const auto clear=u32(c.memory,esp+0x10u);compare_flags(c.abi,clear,0u);
        c.visit(0x387995u);
        if(clear) {
            c.visit(0x387997u);ecx=eax;
            c.visit(0x387999u);edx=ecx;
            c.visit(0x38799bu);c.push(0x38799bu,edi);
            c.visit(0x38799cu);flags.load(c.abi.eflags);ecx=flags.right(ecx,2u,4u,false);save_flags(c,flags);
            c.visit(0x38799fu);eax=0u;logic_flags(c.abi,eax,4u);
            c.visit(0x3879a1u);edi=esi;
            clear_extent(c,0x3879a3u,4u);
            c.visit(0x3879a5u);ecx=edx;
            c.visit(0x3879a7u);ecx&=3u;logic_flags(c.abi,ecx,4u);
            clear_extent(c,0x3879aau,1u);
            c.visit(0x3879acu);edi=c.pop();
        }
    }
    c.visit(0x3879adu);eax=esi;
    c.visit(0x3879afu);esi=c.pop();
    c.visit(0x3879b0u);pop_return(c.memory,c.abi,12u);
}

inline void release_raw_pool(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x3879b3u);c.push(0x3879b3u,argument(c.memory,c.abi,0u));
    c.visit(0x3879b7u);c.push(0x3879b7u,0x3879bdu);c.owner(0x3879b7u,u32(c.memory,0x41b7ecu),4u);
    c.visit(0x3879bdu);ecx=u32(c.memory,0x3912a4u);
    c.visit(0x3879c3u);const auto used=flags.minus(u32(c.memory,ecx),eax,4u);save_flags(c,flags);
    store(c.memory,c.observe,0x3879c3u,ecx,used);
    c.visit(0x3879c5u);c.owner(0x3879c5u,u32(c.memory,0x41b798u),4u,true);
}

inline void allocate(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x387a32u);ecx=u32(c.memory,0x3911ecu);
    c.visit(0x387a38u);logic_flags(c.abi,ecx,4u);
    c.visit(0x387a3au);c.push(0x387a3au,esi);
    c.visit(0x387a3bu);esi=u32(c.memory,esp+0xcu);
    c.visit(0x387a3fu);
    const bool has_arena=ecx!=0u;
    if(has_arena) {
        c.visit(0x387a41u);c.push(0x387a41u,esi);
        c.visit(0x387a42u);c.push(0x387a42u,0x387a47u);sdk_arena::allocate(c);
        c.visit(0x387a47u);edx=eax;
        c.visit(0x387a49u);logic_flags(c.abi,edx,4u);
        c.visit(0x387a4bu);
        if(edx) {
            c.visit(0x387a4du);const auto clear=u32(c.memory,esp+0x10u);compare_flags(c.abi,clear,0u);
            c.visit(0x387a52u);
            if(clear) {
                c.visit(0x387a54u);c.push(0x387a54u,ebx);
                c.visit(0x387a55u);c.push(0x387a55u,edi);
                c.visit(0x387a56u);ecx=esi;
                c.visit(0x387a58u);ebx=ecx;
                c.visit(0x387a5au);flags.load(c.abi.eflags);ecx=flags.right(ecx,2u,4u,false);save_flags(c,flags);
                c.visit(0x387a5du);eax=0u;logic_flags(c.abi,eax,4u);
                c.visit(0x387a5fu);edi=edx;
                clear_extent(c,0x387a61u,4u);
                c.visit(0x387a63u);ecx=ebx;
                c.visit(0x387a65u);ecx&=3u;logic_flags(c.abi,ecx,4u);
                clear_extent(c,0x387a68u,1u);
                c.visit(0x387a6au);edi=c.pop();
                c.visit(0x387a6bu);ebx=c.pop();
                c.visit(0x387a6cu);
            }
        }
    } else {
        c.visit(0x387a6eu);edx=0u;logic_flags(c.abi,edx,4u);
    }
    if(!has_arena || edx) {
        c.visit(0x387a70u);logic_flags(c.abi,edx,4u);
        c.visit(0x387a72u);
    }
    if(!edx) {
        c.visit(0x387a74u);c.push(0x387a74u,u32(c.memory,esp+0x10u));
        c.visit(0x387a78u);esi=flags.plus(esi,4u,4u);save_flags(c,flags);
        c.visit(0x387a7bu);c.push(0x387a7bu,esi);
        c.visit(0x387a7cu);c.push(0x387a7cu,u32(c.memory,esp+0x10u));
        c.visit(0x387a80u);c.push(0x387a80u,0x387a85u);allocate_raw_pool(c);
        c.visit(0x387a85u);edx=eax;
        c.visit(0x387a87u);logic_flags(c.abi,edx,4u);
        c.visit(0x387a89u);
        if(edx) {
            c.visit(0x387a8bu);store(c.memory,c.observe,0x387a8bu,edx,0x6c6f6f70u);
            c.visit(0x387a91u);edx=flags.plus(edx,4u,4u);save_flags(c,flags);
        }
    }
    c.visit(0x387a94u);eax=edx;
    c.visit(0x387a96u);esi=c.pop();
    c.visit(0x387a97u);pop_return(c.memory,c.abi,12u);
}

inline void release(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x387a9au);edx=argument(c.memory,c.abi,0u);
    c.visit(0x387a9eu);eax=edx-4u;
    c.visit(0x387aa1u);ecx=u32(c.memory,eax);
    c.visit(0x387aa3u);compare_flags(c.abi,ecx,0x6c6f6f70u);
    c.visit(0x387aa9u);
    if(ecx==0x6c6f6f70u) {
        c.visit(0x387aabu);c.push(0x387aabu,eax);
        c.visit(0x387aacu);c.push(0x387aacu,0x387ab1u);release_raw_pool(c);
        c.visit(0x387ab1u);
    } else {
        c.visit(0x387ab3u);compare_flags(c.abi,ecx,0x706f6c73u);
        c.visit(0x387ab9u);
        if(ecx==0x706f6c73u) {
            c.visit(0x387abbu);ecx=u32(c.memory,0x3911ecu);
            c.visit(0x387ac1u);logic_flags(c.abi,ecx,4u);
            c.visit(0x387ac3u);
            if(ecx) {
                c.visit(0x387ac5u);c.push(0x387ac5u,edx);
                c.visit(0x387ac6u);c.push(0x387ac6u,0x387acbu);sdk_arena::release(c);
            }
        }
    }
    c.visit(0x387acbu);pop_return(c.memory,c.abi,4u);
}
}
