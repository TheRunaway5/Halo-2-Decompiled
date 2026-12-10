#pragma once

#include "audio/native_tu15_sound_sdk_packet.hpp"
#include "audio/native_tu15_sound_sdk_packet_dma.hpp"

namespace halo2::native_tu15_sound::sdk_voice_unlink {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using sdk_packet_dma::save_flags;

// Retire a whole voice, including every hardware channel in its group.
// The hardware cursor can reference either the first or an interior channel.
inline void unlink_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38afc1u,ebp);ebp=esp;esp-=0x1cu;
    c.push(0x38afc7u,esi);esi=ecx;
    const auto group=u8(c.memory,esi+0x65u);
    const auto apu=u32(c.memory,esi+8u);
    const auto registers=0x390a7cu+12u*group;
    edx=u32(c.memory,registers);
    const auto first_register=edx+0xfe800000u;
    const auto current_register=u32(c.memory,registers+4u)+0xfe800000u;
    const auto next_register=u32(c.memory,registers+8u)+0xfe800000u;
    const auto first=ebp-4u,iteration=ebp-8u,following=ebp-0xcu;
    const auto updates_current=ebp-0x10u,updates_next=ebp-0x14u;
    const auto current_channel=ebp-0x18u,next_channel=ebp-0x1cu;
    c.push(0x38afdau,edi);edi=u32(c.memory,first_register);
    store(c.memory,c.observe,0x38afe1u,first,edi);
    edi=u32(c.memory,current_register);eax=u32(c.memory,next_register);
    store(c.memory,c.observe,0x38affcu,next_channel,eax);
    const auto head=apu+0x488u+8u*group;
    const auto list_entry=esi+0x4cu;
    eax=u32(c.memory,list_entry+4u);
    store(c.memory,c.observe,0x38b00eu,current_channel,edi);
    const auto previous=eax==head?0u:eax-0x4cu;
    edi=previous;
    eax=previous?u16(c.memory,previous+0xau+2u*u8(c.memory,previous+0x64u)):0xffffu;
    c.push(0x38b028u,ebx);
    ebx=u32(c.memory,list_entry);
    const auto successor=ebx==head?0u:ebx-0x4cu;
    store(c.memory,c.observe,successor?0x38b03eu:0x38b030u,following,successor);
    ebx=successor?u16(c.memory,successor+0xcu):0xffffu;
    if(previous) {
        ecx=u32(c.memory,0x391390u)+eax*0x80u+0x7cu;
        eax=(u32(c.memory,ecx)&0xffff0000u)|ebx;
        store(c.memory,c.observe,0x38b05fu,ecx,eax);
    } else {
        ecx=head;
        store(c.memory,c.observe,0x38b063u,first,ebx);
        store(c.memory,c.observe,0x38b066u,first_register,ebx);
    }
    eax=0;
    store(c.memory,c.observe,0x38b071u,iteration,0u);
    store(c.memory,c.observe,0x38b074u,updates_current,0u);
    store(c.memory,c.observe,0x38b077u,updates_next,0u);
    if(u8(c.memory,esi+0x64u))edx=esi+0xcu;
    for(unsigned index=0;index<u8(c.memory,esi+0x64u);++index) {
        edi=u16(c.memory,edx);
        if(u32(c.memory,current_channel)==edi)store(c.memory,c.observe,0x38b08bu,updates_current,1u);
        if(u32(c.memory,next_channel)==edi)store(c.memory,c.observe,0x38b097u,updates_next,1u);
        ecx=u32(c.memory,0x391390u)+edi*0x80u+0x7cu;
        eax=(u32(c.memory,ecx)&0xffff0000u)|edi;
        store(c.memory,c.observe,0x38b0b9u,iteration,index+1u);
        store(c.memory,c.observe,0x38b0bcu,ecx,eax);
        edx+=2u;
    }
    if(u32(c.memory,updates_current)) {
        ecx=ebx;
        if(successor)ebx=u32(c.memory,u32(c.memory,0x391390u)+ebx*0x80u+0x7cu)&0xffffu;
        if(ebx==0xffffu)ebx=u32(c.memory,first);
        store(c.memory,c.observe,0x38b106u,current_register,ecx);
        store(c.memory,c.observe,0x38b12au,next_register,ebx);
    } else if(u32(c.memory,updates_next)) {
        if(!successor)ebx=u32(c.memory,first);
        store(c.memory,c.observe,0x38b12au,next_register,ebx);
    }
    eax=list_entry;c.push(0x38b133u,eax);
    c.push(0x38b134u,0x38b139u);sdk_packet::unlink_packet(c);
    ecx=esi+0x12u;
    const auto stopping=u16(c.memory,ecx)&0x8000u;logic_flags(c.abi,stopping,2u);
    store8(c.memory,c.observe,0x38b141u,esi+0x65u,0xffu);
    ebx=c.pop();
    if(stopping) {
        low16(edx,0x7fffu);
        c.push(0x38b14cu,0x38b151u);sdk_packet::update_voice_flags<false>(c);
    } else {
        eax=u32(c.memory,esi+0x68u);edx=0;
        const auto defer=u32(c.memory,ebp+8u);compare_flags(c.abi,defer,0u);
        store8(c.memory,c.observe,0x38b15bu,eax+0x3fu,1u);
        if(defer) {
            ecx=u32(c.memory,esi+8u)+0x4a0u;eax=esi+0x54u;
            store(c.memory,c.observe,0x38b16du,eax,ecx);
            ecx=u32(c.memory,ecx+4u);store(c.memory,c.observe,0x38b172u,eax+4u,ecx);
            store(c.memory,c.observe,0x38b175u,ecx,eax);
            ecx=u32(c.memory,eax);store(c.memory,c.observe,0x38b179u,ecx+4u,eax);
            eax=u32(c.memory,esi+8u);
            const auto pending=u32(c.memory,eax+0x4b8u)|0x40u;logic_flags(c.abi,pending,4u);
            store(c.memory,c.observe,0x38b17fu,eax+0x4b8u,pending);
            eax=u32(c.memory,esi+8u);
            c.push(0x38b189u,edx);c.push(0x38b18au,edx);
            Flags flags;eax=flags.plus(eax,0x4c8u,4u);save_flags(c,flags);
            c.push(0x38b190u,eax);c.push(0x38b191u,0x38b197u);
            c.owner(0x38b191u,u32(c.memory,0x41b7c4u),12u);
        }
    }
    edi=c.pop();esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}

inline void handle_idle_trap(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0);
    compare_flags(c.abi,eax,0x100u);
    if(eax<0x100u) {
        const auto changing=u32(c.memory,ecx+0x84u);compare_flags(c.abi,changing,0u);
        if(!changing) {
            c.push(0x388b86u,esi);esi=u32(c.memory,0x391390u);edx=eax*0x80u;
            const auto active=u32(c.memory,esi+edx+4u)&0x800000u;logic_flags(c.abi,active,4u);
            esi=c.pop();
            if(!active) {
                ecx=u32(c.memory,ecx+0x88u+4u*eax);
                edx=u16(c.memory,ecx+0xau+2u*u8(c.memory,ecx+0x64u));
                compare_flags(c.abi,eax,edx);
                if(eax==edx) {
                    eax=ecx+0x4cu;const auto next=u32(c.memory,eax);compare_flags(c.abi,next,eax);
                    if(next!=eax) {
                        c.push(0x388bb8u,1u);
                        c.push(0x388bbau,0x388bbfu);unlink_voice(c);
                    }
                }
            }
        }
    }
    pop_return(c.memory,c.abi,4u);
}

// Freeze the voice processor while its linked hardware list is rewritten.
// A running processor acknowledges the fence through the notifier command.
inline void fence_voice_processor(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38eb16u,ebp);ebp=esp;esp-=0x10u;
    c.push(0x38eb1cu,ebx);c.push(0x38eb1du,esi);esi=0;logic_flags(c.abi,0u,4u);
    c.push(0x38eb20u,edi);ecx=ebp-0x10u;ebx=0x29bu;
    const auto request=ebp+8u,fence=ebp-8u;
    store(c.memory,c.observe,0x38eb29u,fence,0u);
    store(c.memory,c.observe,0x38eb2cu,fence+4u,0u);
    store(c.memory,c.observe,0x38eb2fu,fence-4u,0u);
    c.push(0x38eb32u,0x38eb37u);sdk_stop::enter_device_scope(c);
    const auto halt=u32(c.memory,request);compare_flags(c.abi,halt,0u);
    if(!halt) {
        do {eax=u32(c.memory,0xfe820010u)&0xfffffffcu;compare_flags(c.abi,eax,4u);}while(eax<4u);
        store(c.memory,c.observe,0x38ebd7u,0xfe82010cu,1u);
    } else {
        const auto mode=u8(c.memory,0xfe801100u)&0xe0u;logic_flags(c.abi,mode);
        store(c.memory,c.observe,0x38eb47u,request,0u);
        if(!mode) {
            const auto running=u32(c.memory,0xfe802000u)&0x18u;logic_flags(c.abi,running,4u);
            if(running) {
                edi=1u;store(c.memory,c.observe,0x38eb63u,request,edi);
                do {eax=u32(c.memory,0xfe820010u)&0xfffffffcu;compare_flags(c.abi,eax,4u);}while(eax<4u);
                store(c.memory,c.observe,0x38eb73u,0xfe82010cu,0u);
                eax=u32(c.memory,0x3913a0u);compare_flags(c.abi,eax,0u);
                if(eax) {
                    ecx=fence;store(c.memory,c.observe,0x38eb85u,fence,eax);
                    store(c.memory,c.observe,0x38eb88u,fence+4u,edi);
                    c.push(0x38eb8bu,0x38eb90u);sdk_packet::reset_notifiers(c);
                    store(c.memory,c.observe,0x38eb90u,0xfe820104u,2u);
                    for(;;) {
                        ecx=fence;c.push(0x38ebadu,esi);
                        c.push(0x38ebaeu,0x38ebb3u);sdk_packet::notifier_complete(c);
                        logic_flags(c.abi,eax,4u);
                        if(eax)break;
                        c.push(0x38eb9cu,edi);
                        c.push(0x38eb9du,0x38eba3u);c.owner(0x38eb9du,u32(c.memory,0x41b7b8u),4u);
                        eax=ebx--;logic_flags(c.abi,eax,4u);
                        if(!eax)break;
                    }
                    ecx=fence;c.push(0x38ebbau,0x38ebbfu);sdk_packet::reset_notifiers(c);
                } else {
                    c.push(0x38ebc1u,ebx);
                    c.push(0x38ebc2u,0x38ebc8u);c.owner(0x38ebc2u,u32(c.memory,0x41b7b8u),4u);
                }
            }
        }
    }
    ecx=ebp-0x10u;c.push(0x38ebe4u,0x38ebe9u);sdk_stop::leave_device_scope(c);
    eax=u32(c.memory,request);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}

inline void acknowledge_voice_stop(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38b19du,ebp);ebp=esp;c.push(0x38b1a0u,ecx);c.push(0x38b1a1u,ecx);
    store(c.memory,c.observe,0x38b1a2u,ebp-4u,0u);logic_flags(c.abi,0u,4u);
    c.push(0x38b1a6u,ebx);c.push(0x38b1a7u,esi);esi=ecx;
    ecx=ebp-8u;c.push(0x38b1adu,0x38b1b2u);sdk_stop::enter_device_scope(c);
    store(c.memory,c.observe,0x38b1b2u,0x3911f0u,u32(c.memory,0x3911f0u)+1u);
    ecx=u32(c.memory,esi+8u);c.push(0x38b1bbu,1u);ecx+=8u;
    c.push(0x38b1c0u,0x38b1c5u);fence_voice_processor(c);
    ebx=eax;low16(eax,u16(c.memory,esi+0x12u)&0x8001u);
    compare_flags(c.abi,eax,0x8001u,2u);
    if((eax&0xffffu)==0x8001u) {
        c.push(0x38b1d5u,0u);ecx=esi;
        c.push(0x38b1d9u,0x38b1deu);unlink_voice(c);
    }
    logic_flags(c.abi,ebx,4u);
    if(ebx) {
        ecx=u32(c.memory,esi+8u);c.push(0x38b1e5u,0u);ecx+=8u;
        c.push(0x38b1eau,0x38b1efu);fence_voice_processor(c);
    }
    eax=u32(c.memory,esi);ecx=esi;
    c.push(0x38b1f3u,0x38b1f6u);c.owner(0x38b1f3u,u32(c.memory,eax+0x18u),0u);
    ecx=ebp-8u;c.push(0x38b1f9u,0x38b1feu);sdk_stop::leave_device_scope(c);
    esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi);
}
} // namespace halo2::native_tu15_sound::sdk_voice_unlink
