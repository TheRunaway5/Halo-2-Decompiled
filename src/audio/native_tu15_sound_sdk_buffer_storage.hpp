#pragma once

#include "audio/native_tu15_sound_sdk_buffer_dma.hpp"

namespace halo2::native_tu15_sound::sdk_buffer_storage {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using sdk_packet_dma::save_flags;

// 386293 keeps the authored length and loop extent in byte units.
inline void set_buffer_extent(Call &c) {
    auto &eax=c.abi.gp[0];const auto ecx=c.abi.gp[1];
    c.visit(0x386293u);eax=argument(c.memory,c.abi,0u);
    c.visit(0x386297u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x386297u,ecx+0xccu,0u);
    c.visit(0x38629eu);store(c.memory,c.observe,0x38629eu,ecx+0xc4u,eax);
    c.visit(0x3862a4u);eax=argument(c.memory,c.abi,1u);
    c.visit(0x3862a8u);store(c.memory,c.observe,0x3862a8u,ecx+0xc8u,eax);
    c.visit(0x3862aeu);store(c.memory,c.observe,0x3862aeu,ecx+0xd0u,eax);
    c.visit(0x3862b4u);pop_return(c.memory,c.abi,8u);
}

// 38698B distinguishes borrowed fixed storage from an allocation the
// metadata owns. In both cases it publishes the new source extent.
inline void set_buffer_storage(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38698bu);c.push(0x38698bu,ebp);
    c.visit(0x38698cu);ebp=esp;
    c.visit(0x38698eu);c.push(0x38698eu,ecx);
    c.visit(0x38698fu);c.push(0x38698fu,ebx);
    c.visit(0x386990u);c.push(0x386990u,esi);
    c.visit(0x386991u);c.push(0x386991u,edi);
    c.visit(0x386992u);esi=ecx;
    c.visit(0x386994u);ebx=0u;logic_flags(c.abi,ebx,4u);
    c.visit(0x386996u);edi=0x80000000u;
    c.visit(0x38699bu);const auto borrowed=u32(c.memory,esi+8u)&edi;logic_flags(c.abi,borrowed,4u);
    c.visit(0x38699eu);store(c.memory,c.observe,0x38699eu,ebp-4u,ebx);
    c.visit(0x3869a1u);bool clear_pointer=borrowed!=0u;
    if(!borrowed) {
        c.visit(0x3869a3u);eax=u32(c.memory,esi+0xbcu);
        c.visit(0x3869a9u);compare_flags(c.abi,eax,ebx);
        c.visit(0x3869abu);clear_pointer=eax!=ebx;
        if(clear_pointer) {
            c.visit(0x3869adu);c.push(0x3869adu,eax);
            c.visit(0x3869aeu);c.push(0x3869aeu,0x3869b3u);c.owner(0x3869aeu,0x387a9au,4u);
        }
    }
    if(clear_pointer) {c.visit(0x3869b3u);store(c.memory,c.observe,0x3869b3u,esi+0xbcu,ebx);}
    c.visit(0x3869b9u);eax=u32(c.memory,ebp+0xcu);
    c.visit(0x3869bcu);compare_flags(c.abi,eax,ebx);
    c.visit(0x3869beu);store(c.memory,c.observe,0x3869beu,esi+0xc0u,eax);
    c.visit(0x3869c4u);
    if(eax!=ebx) {
        c.visit(0x3869c6u);ecx=u32(c.memory,ebp+8u);
        c.visit(0x3869c9u);compare_flags(c.abi,ecx,ebx);
        c.visit(0x3869cbu);
        if(ecx!=ebx) {
            c.visit(0x3869cdu);const auto ownership=u32(c.memory,esi+8u)|edi;
            logic_flags(c.abi,ownership,4u);store(c.memory,c.observe,0x3869cdu,esi+8u,ownership);
            c.visit(0x3869d0u);store(c.memory,c.observe,0x3869d0u,esi+0xbcu,ecx);
            c.visit(0x3869d6u);
        } else {
            c.visit(0x3869d8u);const auto ownership=u8(c.memory,esi+0xbu)&0x7fu;
            logic_flags(c.abi,ownership);store8(c.memory,c.observe,0x3869d8u,esi+0xbu,ownership);
            c.visit(0x3869dcu);c.push(0x3869dcu,ebx);
            c.visit(0x3869ddu);c.push(0x3869ddu,eax);
            c.visit(0x3869deu);c.push(0x3869deu,0x61645344u);
            c.visit(0x3869e3u);c.push(0x3869e3u,0x3869e8u);c.owner(0x3869e3u,0x387a32u,12u);
            c.visit(0x3869e8u);store(c.memory,c.observe,0x3869e8u,esi+0xbcu,eax);
            c.visit(0x3869eeu);eax=flags.minus(0u,eax,4u);save_flags(c,flags);
            c.visit(0x3869f0u);eax=flags.borrow(eax,eax,4u);save_flags(c,flags);
            c.visit(0x3869f2u);eax&=0x7ff8fff2u;logic_flags(c.abi,eax,4u);
            c.visit(0x3869f7u);eax=flags.plus(eax,0x8007000eu,4u);save_flags(c,flags);
            c.visit(0x3869fcu);store(c.memory,c.observe,0x3869fcu,ebp-4u,eax);
        }
    }
    c.visit(0x3869ffu);c.push(0x3869ffu,u32(c.memory,esi+0xc0u));
    c.visit(0x386a05u);ecx=esi;
    c.visit(0x386a07u);c.push(0x386a07u,ebx);
    c.visit(0x386a08u);c.push(0x386a08u,0x386a0du);set_buffer_extent(c);
    c.visit(0x386a0du);eax=u32(c.memory,ebp-4u);
    c.visit(0x386a10u);edi=c.pop();
    c.visit(0x386a11u);esi=c.pop();
    c.visit(0x386a12u);ebx=c.pop();
    c.visit(0x386a13u);esp=ebp;ebp=c.pop();
    c.visit(0x386a14u);pop_return(c.memory,c.abi,8u);
}

// 38A79E shares a live DMA mapping only for the same aligned source
// address and page count. A new mapping is published by its platform owner.
inline void retain_buffer_mapping(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a79eu);c.push(0x38a79eu,ebp);
    c.visit(0x38a79fu);ebp=esp;
    c.visit(0x38a7a1u);c.push(0x38a7a1u,ecx);
    c.visit(0x38a7a2u);c.push(0x38a7a2u,ecx);
    c.visit(0x38a7a3u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a7a3u,ebp-4u,0u);
    c.visit(0x38a7a7u);c.push(0x38a7a7u,ebx);
    c.visit(0x38a7a8u);ebx=u32(c.memory,ebp+8u);
    c.visit(0x38a7abu);c.push(0x38a7abu,esi);
    c.visit(0x38a7acu);c.push(0x38a7acu,edi);
    c.visit(0x38a7adu);edi=ecx;
    c.visit(0x38a7afu);ecx=u32(c.memory,ebp+0xcu);
    c.visit(0x38a7b2u);eax=ebx;
    c.visit(0x38a7b4u);eax&=0xfffu;logic_flags(c.abi,eax,4u);
    c.visit(0x38a7b9u);esi=eax+ecx+0xfffu;
    c.visit(0x38a7c0u);ecx=ebp-8u;
    c.visit(0x38a7c3u);flags.load(c.abi.eflags);esi=flags.right(esi,12u,4u,false);save_flags(c,flags);
    c.visit(0x38a7c6u);ebx&=0xfffff000u;logic_flags(c.abi,ebx,4u);
    c.visit(0x38a7ccu);c.push(0x38a7ccu,0x38a7d1u);sdk_stop::enter_device_scope(c);
    c.visit(0x38a7d1u);ecx=edi+4u;
    c.visit(0x38a7d4u);eax=u32(c.memory,ecx);
    c.visit(0x38a7d6u);
    bool shared=false;
    for(;;) {
        c.visit(0x38a7ebu);compare_flags(c.abi,eax,ecx);
        c.visit(0x38a7edu);
        if(eax==ecx)break;
        c.visit(0x38a7d8u);const auto count=u32(c.memory,eax+0xcu);compare_flags(c.abi,count,0u);
        c.visit(0x38a7dcu);
        if(count) {
            c.visit(0x38a7deu);const auto base=u32(c.memory,eax+0x10u);compare_flags(c.abi,ebx,base);
            c.visit(0x38a7e1u);
            if(ebx==base) {
                c.visit(0x38a7e3u);const auto pages=u16(c.memory,eax+0xau);compare_flags(c.abi,esi,pages,2u);
                c.visit(0x38a7e7u);shared=(esi&0xffffu)==pages;
                if(shared)break;
            }
        }
        c.visit(0x38a7e9u);eax=u32(c.memory,eax);
    }
    if(shared) {
        c.visit(0x38a826u);flags.load(c.abi.eflags);
        const auto count=flags.increment(u32(c.memory,eax+0xcu),4u,false);save_flags(c,flags);
        store(c.memory,c.observe,0x38a826u,eax+0xcu,count);
        c.visit(0x38a829u);edi=eax;
        c.visit(0x38a82bu);
    } else {
        c.visit(0x38a7efu);c.push(0x38a7efu,esi);
        c.visit(0x38a7f0u);c.push(0x38a7f0u,ebx);
        c.visit(0x38a7f1u);ecx=edi;
        c.visit(0x38a7f3u);c.push(0x38a7f3u,0x38a7f8u);sdk_buffer_dma::reserve_mapping_slots(c);
        c.visit(0x38a7f8u);edi=eax;
        c.visit(0x38a7fau);logic_flags(c.abi,edi,4u);
        c.visit(0x38a7fcu);
        if(edi) {
            c.visit(0x38a7feu);ecx=ebp-8u;
            c.visit(0x38a801u);c.push(0x38a801u,0x38a806u);sdk_stop::leave_device_scope(c);
            c.visit(0x38a806u);eax=esi&0xffffu;
            c.visit(0x38a809u);c.push(0x38a809u,eax);
            c.visit(0x38a80au);eax=u16(c.memory,edi+8u);
            c.visit(0x38a80eu);c.push(0x38a80eu,ebx);
            c.visit(0x38a80fu);c.push(0x38a80fu,eax);
            c.visit(0x38a810u);c.push(0x38a810u,0x38a815u);c.owner(0x38a810u,0x38a4f9u,12u);
        }
    }
    c.visit(0x38a815u);ecx=ebp-8u;
    c.visit(0x38a818u);c.push(0x38a818u,0x38a81du);sdk_stop::leave_device_scope(c);
    c.visit(0x38a81du);eax=edi;
    c.visit(0x38a81fu);edi=c.pop();
    c.visit(0x38a820u);esi=c.pop();
    c.visit(0x38a821u);ebx=c.pop();
    c.visit(0x38a822u);esp=ebp;ebp=c.pop();
    c.visit(0x38a823u);pop_return(c.memory,c.abi,8u);
}
} // namespace halo2::native_tu15_sound::sdk_buffer_storage
