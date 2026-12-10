#pragma once

#include "audio/native_tu15_sound_sdk_packet.hpp"
#include "audio/native_tu15_sound_sdk_packet_dma.hpp"

namespace halo2::native_tu15_sound::sdk_frontend_dpc {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using sdk_packet_dma::save_flags;

// The frontend memory adapter uses the original site to distinguish typed
// register traffic, and source observers can interrupt at those boundaries.
inline void visit(Call &c,std::uint32_t site) {
    c.visit(site);
}

// 38E574 changes only the writable privilege bit while retaining the
// other bits read from FE801510. The worker owns the scoped exclusion.
inline void frontend_privilege(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    constexpr std::uint32_t privilege=0xfe801510u;
    visit(c,0x38e574u);c.push(0x38e574u,ebp);
    visit(c,0x38e575u);ebp=esp;
    visit(c,0x38e577u);c.push(0x38e577u,ecx);
    visit(c,0x38e578u);c.push(0x38e578u,ecx);
    visit(c,0x38e579u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38e579u,ebp-4u,0u);
    visit(c,0x38e57du);ecx=ebp-8u;
    visit(c,0x38e580u);c.push(0x38e580u,0x38e585u);sdk_stop::enter_device_scope(c);
    visit(c,0x38e585u);eax=u32(c.memory,privilege);
    visit(c,0x38e58au);ecx=0;logic_flags(c.abi,ecx,4u);
    visit(c,0x38e58cu);const auto request=u32(c.memory,ebp+8u);compare_flags(c.abi,request,ecx);
    visit(c,0x38e58fu);ecx=unsigned(request!=0);
    visit(c,0x38e592u);ecx^=eax;logic_flags(c.abi,ecx,4u);
    visit(c,0x38e594u);ecx&=1u;logic_flags(c.abi,ecx,4u);
    visit(c,0x38e597u);ecx^=eax;logic_flags(c.abi,ecx,4u);
    visit(c,0x38e599u);
    const auto before=std::bit_cast<std::array<std::byte,4>>(eax);
    const auto after=std::bit_cast<std::array<std::byte,4>>(ecx);
    c.memory.write(privilege,after);
    if(c.observe)c.observe({0x38e599u,privilege,{before.begin(),before.end()},{after.begin(),after.end()}});
    visit(c,0x38e59fu);ecx=ebp-8u;
    visit(c,0x38e5a2u);c.push(0x38e5a2u,0x38e5a7u);sdk_stop::leave_device_scope(c);
    visit(c,0x38e5a7u);esp=ebp;ebp=c.pop();
    visit(c,0x38e5a8u);pop_return(c.memory,c.abi,4u);
}

inline void drain_frontend_commands(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    constexpr std::uint32_t counter=0x3911e4u;
    Flags flags;
    visit(c,0x388915u);eax=u32(c.memory,counter);
    visit(c,0x38891au);c.push(0x38891au,ebx);
    visit(c,0x38891bu);c.push(0x38891bu,esi);
    visit(c,0x38891cu);esi=u32(c.memory,0x391380u);
    visit(c,0x388922u);c.push(0x388922u,edi);
    visit(c,0x388923u);c.push(0x388923u,0x64u);
    visit(c,0x388925u);flags.load(c.abi.eflags);eax=flags.increment(eax,4u,false);save_flags(c,flags);
    visit(c,0x388926u);ebx=c.pop();
    visit(c,0x388927u);store(c.memory,c.observe,0x388927u,counter,eax);
    visit(c,0x38892cu);edi=ecx+8u;
    visit(c,0x38892fu);eax=~eax;
    visit(c,0x388931u);store(c.memory,c.observe,0x388931u,esi,eax);
    visit(c,0x388933u);c.push(0x388933u,1u);
    visit(c,0x388935u);ecx=edi;
    visit(c,0x388937u);c.push(0x388937u,0x38893cu);frontend_privilege(c);
    visit(c,0x38893cu);eax=u32(c.memory,0x391384u);
    visit(c,0x388941u);store(c.memory,c.observe,0x388941u,0xfe801324u,eax);
    visit(c,0x388946u);eax=u32(c.memory,counter);
    visit(c,0x38894bu);c.push(0x38894bu,0u);
    visit(c,0x38894du);ecx=edi;
    visit(c,0x38894fu);store(c.memory,c.observe,0x38894fu,0xfe801334u,eax);
    visit(c,0x388954u);c.push(0x388954u,0x388959u);frontend_privilege(c);
    visit(c,0x388959u);
    for(;;) {
        visit(c,0x38896au);eax=u32(c.memory,esi);
        visit(c,0x38896cu);const auto expected=u32(c.memory,counter);compare_flags(c.abi,eax,expected);
        visit(c,0x388972u);if(eax==expected)break;
        visit(c,0x38895bu);eax=ebx;
        visit(c,0x38895du);--ebx;
        visit(c,0x38895eu);logic_flags(c.abi,eax,4u);
        visit(c,0x388960u);if(!eax)break;
        visit(c,0x388962u);c.push(0x388962u,1u);
        visit(c,0x388964u);c.push(0x388964u,0x38896au);c.owner(0x388964u,u32(c.memory,0x41b7b8u),4u);
    }
    visit(c,0x388974u);edi=c.pop();
    visit(c,0x388975u);esi=c.pop();
    visit(c,0x388976u);ebx=c.pop();
    visit(c,0x388977u);pop_return(c.memory,c.abi);
}

// A notified voice can unlink itself, so read its link after the call.
// A self-link restarts the current active list from its retained head.
inline void service_voice_lists(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    visit(c,0x388978u);c.push(0x388978u,ebp);
    visit(c,0x388979u);ebp=esp;
    visit(c,0x38897bu);c.push(0x38897bu,ecx);
    visit(c,0x38897cu);c.push(0x38897cu,ebx);
    visit(c,0x38897du);c.push(0x38897du,esi);
    visit(c,0x38897eu);c.push(0x38897eu,edi);
    visit(c,0x38897fu);esi=ecx;
    visit(c,0x388981u);c.push(0x388981u,0x388986u);drain_frontend_commands(c);
    visit(c,0x388986u);ebx=esi+0x488u;
    visit(c,0x38898cu);store(c.memory,c.observe,0x38898cu,ebp-4u,3u);
    do {
        visit(c,0x388993u);edi=u32(c.memory,ebx);
        visit(c,0x388995u);
        for(;;) {
            visit(c,0x3889b7u);compare_flags(c.abi,edi,ebx);
            visit(c,0x3889b9u);if(edi==ebx)break;
            visit(c,0x388997u);ecx=edi-0x4cu;
            visit(c,0x38899au);eax=u32(c.memory,ecx);
            visit(c,0x38899cu);c.push(0x38899cu,0x38899fu);c.owner(0x38899cu,u32(c.memory,eax+0x18u),0u);
            visit(c,0x38899fu);const auto count=flags.plus(u32(c.memory,esi+0x84u),1u,4u);save_flags(c,flags);
            store(c.memory,c.observe,0x38899fu,esi+0x84u,count);
            visit(c,0x3889a6u);eax=u32(c.memory,edi);
            visit(c,0x3889a8u);const auto self=eax==edi;compare_flags(c.abi,eax,edi);
            visit(c,0x3889aau);edi=eax;
            visit(c,0x3889acu);
            if(self) {visit(c,0x3889aeu);edi=u32(c.memory,ebx);}
            visit(c,0x3889b0u);const auto prior=flags.minus(u32(c.memory,esi+0x84u),1u,4u);save_flags(c,flags);
            store(c.memory,c.observe,0x3889b0u,esi+0x84u,prior);
        }
        visit(c,0x3889bbu);ebx=flags.plus(ebx,8u,4u);save_flags(c,flags);
        visit(c,0x3889beu);const auto remaining=flags.increment(u32(c.memory,ebp-4u),4u,true);save_flags(c,flags);
        store(c.memory,c.observe,0x3889beu,ebp-4u,remaining);
        visit(c,0x3889c1u);
        if(!remaining)break;
    }while(true);
    visit(c,0x3889c3u);edi=esi+0x4a0u;
    for(;;) {
        visit(c,0x3889c9u);c.push(0x3889c9u,u32(c.memory,edi));
        visit(c,0x3889cbu);const auto count=flags.plus(u32(c.memory,esi+0x84u),1u,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x3889cbu,esi+0x84u,count);
        visit(c,0x3889d2u);c.push(0x3889d2u,0x3889d7u);sdk_packet::unlink_packet(c);
        visit(c,0x3889d7u);const auto prior=flags.minus(u32(c.memory,esi+0x84u),1u,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x3889d7u,esi+0x84u,prior);
        visit(c,0x3889deu);compare_flags(c.abi,edi,eax);
        visit(c,0x3889e0u);if(edi==eax)break;
        visit(c,0x3889e2u);ecx=eax-0x54u;
        visit(c,0x3889e5u);eax=u32(c.memory,ecx);
        visit(c,0x3889e7u);c.push(0x3889e7u,0x3889eau);c.owner(0x3889e7u,u32(c.memory,eax+0x18u),0u);
        visit(c,0x3889eau);
    }
    visit(c,0x3889ecu);edi=c.pop();
    visit(c,0x3889edu);esi=c.pop();
    visit(c,0x3889eeu);ebx=c.pop();
    visit(c,0x3889efu);esp=ebp;ebp=c.pop();
    visit(c,0x3889f0u);pop_return(c.memory,c.abi);
}

inline void dispatch_pending_events(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    visit(c,0x3890f0u);c.push(0x3890f0u,ebx);
    visit(c,0x3890f1u);c.push(0x3890f1u,ebp);
    visit(c,0x3890f2u);c.push(0x3890f2u,esi);
    visit(c,0x3890f3u);c.push(0x3890f3u,edi);
    visit(c,0x3890f4u);edi=u32(c.memory,0x41b7f4u);
    visit(c,0x3890fau);esi=ecx;
    visit(c,0x3890fcu);ebp=0x3889f1u;
    visit(c,0x389101u);ebx=0x3912d8u;
    visit(c,0x389106u);
    for(;;) {
        visit(c,0x38911fu);c.push(0x38911fu,esi);
        visit(c,0x389120u);c.push(0x389120u,ebp);
        visit(c,0x389121u);c.push(0x389121u,ebx);
        visit(c,0x389122u);c.push(0x389122u,0x389124u);c.owner(0x389122u,edi,12u);
        visit(c,0x389124u);const auto pending=u8(c.memory,esi+0x4c0u)&1u;logic_flags(c.abi,pending);
        visit(c,0x38912bu);if(!pending)break;
        visit(c,0x389108u);const auto voices=u8(c.memory,esi+0x4c0u)&0x40u;logic_flags(c.abi,voices);
        visit(c,0x38910fu);
        if(voices) {
            visit(c,0x389111u);ecx=esi;
            visit(c,0x389113u);c.push(0x389113u,0x389118u);service_voice_lists(c);
        }
        visit(c,0x389118u);store(c.memory,c.observe,0x389118u,esi+0x4c0u,0u);logic_flags(c.abi,0u,4u);
    }
    visit(c,0x38912du);edi=c.pop();
    visit(c,0x38912eu);esi=c.pop();
    visit(c,0x38912fu);ebp=c.pop();
    visit(c,0x389130u);ebx=c.pop();
    visit(c,0x389131u);pop_return(c.memory,c.abi);
}

inline void dispatch_thunk(Call &c) {
    visit(c,0x38918cu);c.abi.gp[1]=argument(c.memory,c.abi,1);
    visit(c,0x389190u);c.push(0x389190u,0x389195u);dispatch_pending_events(c);
    visit(c,0x389195u);pop_return(c.memory,c.abi,16u);
}
} // namespace halo2::native_tu15_sound::sdk_frontend_dpc
