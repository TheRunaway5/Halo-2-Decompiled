#pragma once

#include "audio/native_tu15_sound_sdk_stop.hpp"

namespace halo2::native_tu15_sound::sdk_packet {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using source_stop::acquire_sdk_exclusion;
using source_stop::release_sdk_exclusion;

constexpr std::uint32_t packet_pending=0x8000000au;

inline void reset_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=argument(c.memory,c.abi,0);
    eax=u32(c.memory,ecx+8u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        store(c.memory,c.observe,0x389475u,eax,0u);
        logic_flags(c.abi,0u,4u);
    }
    eax=u32(c.memory,ecx+0xcu);
    logic_flags(c.abi,eax,4u);
    if(eax)store(c.memory,c.observe,0x38947fu,eax,packet_pending);
    pop_return(c.memory,c.abi,4u);
}

inline void unlink_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x383d40u);eax=argument(c.memory,c.abi,0);
    c.visit(0x383d44u);ecx=u32(c.memory,eax);
    c.visit(0x383d46u);compare_flags(c.abi,ecx,eax);
    c.visit(0x383d48u);
    if(ecx!=eax) {
        c.visit(0x383d4au);edx=u32(c.memory,eax+4u);
        c.visit(0x383d4du);store(c.memory,c.observe,0x383d4du,ecx+4u,edx);
        c.visit(0x383d50u);ecx=u32(c.memory,eax+4u);
        c.visit(0x383d53u);edx=u32(c.memory,eax);
        c.visit(0x383d55u);store(c.memory,c.observe,0x383d55u,ecx,edx);
        c.visit(0x383d57u);store(c.memory,c.observe,0x383d57u,eax+4u,eax);
        c.visit(0x383d5au);store(c.memory,c.observe,0x383d5au,eax,eax);
    }
    c.visit(0x383d5cu);pop_return(c.memory,c.abi,4u);
}

template<bool Set>
inline void update_voice_flags(Call &c) {
    constexpr auto site=Set?0x38a99eu:0x38c5cau;
    c.visit(site);
    const auto address=c.abi.gp[1],bits=c.abi.gp[2]&0xffffu;
    const auto prior=u16(c.memory,address);
    const auto result=Set?(prior|bits):(prior&bits);
    logic_flags(c.abi,result,2u);
    store16(c.memory,c.observe,site,address,result);
    c.visit(site+3u);
    pop_return(c.memory,c.abi);
}

inline void has_pending_packet(Call &c) {
    auto &eax=c.abi.gp[0];
    const auto voice=c.abi.gp[1];
    eax=voice+0xa8u;
    const auto first=u32(c.memory,eax);
    compare_flags(c.abi,first,eax);
    if(first==eax) {
        eax=0;
        const auto outstanding=u32(c.memory,voice+0x194u);
        compare_flags(c.abi,outstanding,0u);
        if(!outstanding) {
            pop_return(c.memory,c.abi);
            return;
        }
    }
    eax=1u;
    logic_flags(c.abi,eax,4u);
    pop_return(c.memory,c.abi);
}

// A discontinuity drains a queued stream before stopping it. An idle
// stream takes the original immediate flush path.
inline void discontinuity_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389beeu,esi);
    c.push(0x389befu,edi);
    esi=ecx;edi=0;
    logic_flags(c.abi,edi,4u);
    c.push(0x389bf4u,0x389bf9u);
    has_pending_packet(c);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        ecx=esi+0x12u;
        low16(edx,0x800u);
        c.push(0x389c04u,0x389c09u);
        update_voice_flags<true>(c);
    } else {
        c.push(0x389c0bu,1u);
        ecx=esi;
        c.push(0x389c0fu,0x389c14u);
        sdk_stop::flush_voice(c);
        edi=eax;
    }
    eax=edi;edi=c.pop();esi=c.pop();
    pop_return(c.memory,c.abi);
}

inline void discontinuity_stream(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x384d1cu,esi);
    c.push(0x384d1du,0x384d22u);
    acquire_sdk_exclusion(c);
    const auto disabled=u32(c.memory,sdk_stop::sdk_disabled);
    compare_flags(c.abi,disabled,0u);
    esi=eax&0xffu;
    if(!disabled) {
        eax=u32(c.memory,esp+8u);
        ecx=u32(c.memory,eax+0x24u);
        c.push(0x384d4bu,edi);
        c.push(0x384d4cu,0x384d51u);
        discontinuity_voice(c);
        edi=eax;
    }
    logic_flags(c.abi,esi,4u);
    if(esi)release_sdk_exclusion(c,disabled?0x384d32u:0x384d57u,disabled?0x384d37u:0x384d5cu);
    if(disabled)eax=sdk_stop::failed;
    else {eax=edi;edi=c.pop();}
    esi=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void notifier_complete(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    const auto publish_flags=[&]{c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();};
    c.visit(0x3894e7u);eax=argument(c.memory,c.abi,0);
    c.visit(0x3894ebu);ecx=u32(c.memory,ecx);
    c.visit(0x3894edu);flags.load(c.abi.eflags);eax=flags.shift(eax,4u,4u);publish_flags();
    c.visit(0x3894f0u);eax=u8(c.memory,ecx+eax+0xfu);
    c.visit(0x3894f5u);eax=flags.increment(eax,4u,true);publish_flags();
    c.visit(0x3894f6u);
    if(eax) {
        c.visit(0x3894f8u);eax=flags.minus(eax,0x7fu,4u);publish_flags();
        c.visit(0x3894fbu);eax=0;logic_flags(c.abi,eax,4u);
        c.visit(0x3894fdu);
    } else {
        c.visit(0x3894ffu);logic_flags(c.abi,0u,4u);
        c.visit(0x389501u);flags.load(c.abi.eflags);eax=flags.increment(eax,4u,false);publish_flags();
    }
    c.visit(0x389502u);pop_return(c.memory,c.abi,4u);
}

inline void reset_notifiers(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edx=0;eax=0;
    const auto count=u32(c.memory,ecx+4u);
    compare_flags(c.abi,count,0u);
    if(count) {
        c.push(0x38a9cdu,esi);
        do {
            esi=u32(c.memory,ecx);
            store8(c.memory,c.observe,0x38a9d0u,esi+edx+0xfu,0x80u);
            ++eax;edx+=0x10u;
            compare_flags(c.abi,eax,u32(c.memory,ecx+4u));
        }while(eax<u32(c.memory,ecx+4u));
        esi=c.pop();
    }
    pop_return(c.memory,c.abi);
}

inline void assign_notifiers(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=(argument(c.memory,c.abi,0)<<4u)+u32(c.memory,0x3913a0u);
    store(c.memory,c.observe,0x38bb61u,ecx,eax);
    eax=argument(c.memory,c.abi,1);
    store(c.memory,c.observe,0x38bb67u,ecx+4u,eax);
    c.push(0x38bb6au,0x38bb6fu);
    reset_notifiers(c);
    pop_return(c.memory,c.abi,8u);
}

inline void bind_stream_notifiers(Call &c) {
    auto &eax=c.abi.gp[0];
    eax=argument(c.memory,c.abi,0)&0xffffu;
    c.push(0x38bb77u,4u);eax=eax*4u+2u;
    c.push(0x38bb80u,eax);c.push(0x38bb81u,0x38bb86u);
    assign_notifiers(c);
    pop_return(c.memory,c.abi,4u);
}

// Each hardware voice slot receives a full set of commands after the
// allocator, retained mix parameters and FIFO all accept it.
inline void activate_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38bb89u,ebp);ebp=esp;esp-=0x38u;
    const auto result=ebp-4u,scope=ebp-0x14u;
    store(c.memory,c.observe,0x38bb8fu,result,0u);
    store(c.memory,c.observe,0x38bb93u,scope+4u,0u);
    logic_flags(c.abi,0u,4u);
    c.push(0x38bb97u,ebx);c.push(0x38bb98u,esi);
    esi=ecx;ecx=scope;
    c.push(0x38bb9eu,0x38bba3u);
    sdk_stop::enter_device_scope(c);
    ebx=esi+0x12u;
    const auto active=u8(c.memory,ebx)&1u;
    logic_flags(c.abi,active);
    if(!active) {
        ecx=u32(c.memory,esi+8u);
        c.push(0x38bbb2u,esi);c.push(0x38bbb3u,0x38bbb8u);
        c.owner(0x38bbb3u,0x388817u,4u);
        logic_flags(c.abi,eax,4u);
        store(c.memory,c.observe,0x38bbbau,result,eax);
        if(!(eax&0x80000000u)) {
            c.push(0x38bbc3u,edi);eax=0;logic_flags(c.abi,0u,4u);
            edi=esi+0xcu;low16(eax,u16(c.memory,edi));ecx=esi+0x68u;
            c.push(0x38bbcfu,eax);c.push(0x38bbd0u,0x38bbd5u);
            bind_stream_notifiers(c);
            low16(edx,1u);ecx=ebx;
            c.push(0x38bbdbu,0x38bbe0u);
            update_voice_flags<true>(c);
            ebx=esi+0x14u;
            c.push(0x38bbe3u,ebx);eax=ebp-8u;
            c.push(0x38bbe7u,eax);ecx=esi;
            c.push(0x38bbeau,0x38bbefu);c.owner(0x38bbeau,0x38abc6u,8u);
            eax=ebp-0x38u;
            c.push(0x38bbf2u,eax);ecx=esi;
            c.push(0x38bbf5u,0x38bbfau);c.owner(0x38bbf5u,0x38ac77u,4u);
            eax=ebp-0xcu;
            c.push(0x38bbfdu,eax);ecx=esi;
            c.push(0x38bc00u,0x38bc05u);c.owner(0x38bc00u,0x38aecbu,4u);
            eax=0;
            compare_flags(c.abi,u8(c.memory,esi+0x64u),0u,1u);
            while(eax<u8(c.memory,esi+0x64u)) {
                do {
                    ecx=u32(c.memory,0xfe820010u)&0xfffffffcu;
                    compare_flags(c.abi,ecx,0x48u);
                }while(ecx<0x48u);
                logic_flags(c.abi,eax,4u);
                ecx=u16(c.memory,edi);
                store(c.memory,c.observe,0x38bc23u,0xfe8202f8u,ecx);
                ecx=u32(c.memory,ebx);
                if(eax) {ecx|=0x400000u;logic_flags(c.abi,ecx,4u);}
                store(c.memory,c.observe,0x38bc33u,0xfe820304u,ecx);
                constexpr std::array<std::array<std::uint32_t,3>,10> voice_commands{{
                    {0x38bc3cu,0xfe820318u,0x18u},{0x38bc45u,0xfe820308u,0x1cu},
                    {0x38bc4eu,0xfe82030cu,0x20u},{0x38bc57u,0xfe820310u,0x24u},
                    {0x38bc60u,0xfe820314u,0x28u},{0x38bc69u,0xfe820350u,0x2cu},
                    {0x38bc72u,0xfe82036cu,0x30u},{0x38bc7bu,0xfe820370u,0x34u},
                    {0x38bc84u,0xfe820374u,0x38u},{0x38bc8du,0xfe820378u,0x3cu},
                }};
                for(const auto &[site,address,offset]:voice_commands) {
                    ecx=u32(c.memory,esi+offset);
                    store(c.memory,c.observe,site,address,ecx);
                }
                ecx=u32(c.memory,ebp-8u);
                store(c.memory,c.observe,0x38bc96u,0xfe820300u,ecx);
                ecx=u32(c.memory,ebp+eax*4u-0x38u);
                store(c.memory,c.observe,0x38bca0u,0xfe820360u,ecx);
                ecx=u32(c.memory,ebp+eax*4u-0x2cu);
                store(c.memory,c.observe,0x38bcaau,0xfe820364u,ecx);
                ecx=u32(c.memory,ebp+eax*4u-0x20u);
                store(c.memory,c.observe,0x38bcb4u,0xfe820368u,ecx);
                ecx=u32(c.memory,ebp-0xcu);
                store(c.memory,c.observe,0x38bcbdu,0xfe82037cu,ecx);
                store(c.memory,c.observe,0x38bcc3u,0xfe82031cu,0xffffu);
                ecx=u8(c.memory,esi+0x64u);++eax;edi+=2u;
                compare_flags(c.abi,eax,ecx);
                if(eax>=ecx)break;
            }
            eax=u32(c.memory,esi+0x70u);
            const auto hrtf=u32(c.memory,eax+8u)&0x200010u;
            logic_flags(c.abi,hrtf,4u);
            edi=c.pop();
            if(hrtf) {
                c.push(0x38bce9u,0u);c.push(0x38bcebu,0u);ecx=esi;
                c.push(0x38bcefu,0x38bcf4u);c.owner(0x38bcefu,0x38b3c0u,8u);
            }
        }
    }
    ecx=scope;
    c.push(0x38bcf7u,0x38bcfcu);
    sdk_stop::leave_device_scope(c);
    eax=u32(c.memory,result);
    esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi);
}

// A new hardware buffer can span several queued entries. Buffered packets
// are admitted until the first policy boundary or the 16-entry segment cap.
inline void stage_packets(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389ae9u,ebp);ebp=esp;
    c.push(0x389aecu,ecx);
    const auto result=ebp-4u;
    store(c.memory,c.observe,0x389aedu,result,0u);logic_flags(c.abi,0u,4u);
    c.push(0x389af1u,ebx);ebx=u32(c.memory,ebp+8u);
    c.push(0x389af5u,esi);eax=(ebx+9u)<<4u;
    esi=ecx;c.push(0x389afeu,edi);edi=eax+esi;
    const auto segments=u32(c.memory,edi);
    compare_flags(c.abi,segments,0u);
    if(!segments) {
        bool schedule=false;
        do {
            ecx=esi+0xa8u;eax=u32(c.memory,ecx);
            compare_flags(c.abi,eax,ecx);
            if(eax==ecx)break;
            c.push(0x389b13u,eax);c.push(0x389b14u,ebx);ecx=esi;
            c.push(0x389b17u,0x389b1cu);c.owner(0x389b17u,0x3896f8u,8u);
            logic_flags(c.abi,eax,4u);
            if(!eax)break;
            eax=u32(c.memory,esi+0x80u);
            const auto single=u8(c.memory,eax+0xbu)&0x60u;
            logic_flags(c.abi,single);
            store(c.memory,c.observe,0x389b2au,result,1u);
            if(single) {schedule=true;break;}
            const auto count=u32(c.memory,edi);
            compare_flags(c.abi,count,16u);
            if(count>=16u) {schedule=true;break;}
        }while(true);
        if(!schedule) {
            const auto admitted=u32(c.memory,result);
            compare_flags(c.abi,admitted,0u);
            schedule=admitted!=0;
        }
        if(schedule) {
            c.push(0x389b3eu,ebx);ecx=esi;
            c.push(0x389b41u,0x389b46u);c.owner(0x389b41u,0x38985bu,4u);
        }
    }
    eax=u32(c.memory,result);
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}

// The original scheduler examines the current notifier before its peer.
// It starts at the outstanding-count tail when staging more input.
inline void service_packets(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389dceu,ebp);ebp=esp;esp-=0x14u;
    const auto result=ebp-4u,checked=ebp-8u,rescan=ebp-0xcu,scope=ebp-0x14u;
    store(c.memory,c.observe,0x389dd4u,result,0u);
    store(c.memory,c.observe,0x389dd8u,ebp-0x10u,0u);
    c.push(0x389ddcu,esi);
    esi=ecx;ecx=scope;
    store(c.memory,c.observe,0x389de2u,rescan,1u);
    c.push(0x389de9u,0x389deeu);
    sdk_stop::enter_device_scope(c);
    c.push(0x389deeu,ebx);c.push(0x389defu,edi);
    const auto flags_address=esi+0x12u;
    do {
        edi=u32(c.memory,esi+0x190u);
        store(c.memory,c.observe,0x389df6u,checked,0u);
        logic_flags(c.abi,0u,4u);
        ebx=esi+0x68u;
        do {
            c.push(0x389dfdu,edi);ecx=ebx;
            c.push(0x389e00u,0x389e05u);
            notifier_complete(c);
            logic_flags(c.abi,eax,4u);
            if(!eax)break;
            c.push(0x389e09u,0u);c.push(0x389e0bu,edi);ecx=esi;
            c.push(0x389e0eu,0x389e13u);
            c.owner(0x389e0eu,0x389c1bu,8u);
            store(c.memory,c.observe,0x389e13u,result,u32(c.memory,result)|1u);
            logic_flags(c.abi,u16(c.memory,flags_address)&0x1000u,2u);
            if(u16(c.memory,flags_address)&0x1000u) {
                ecx=u32(c.memory,ebx);eax=edi<<4u;
                if(!u8(c.memory,ecx+eax+0xeu)) {
                    store16(c.memory,c.observe,0x389e2du,flags_address,u16(c.memory,flags_address)&0xefffu);
                    low16(eax,u16(c.memory,flags_address)|0x2000u);
                    store16(c.memory,c.observe,0x389e3bu,flags_address,eax);
                }
            }
            edi=(edi-1u)&1u;
            const auto count=u32(c.memory,checked)+1u;
            store(c.memory,c.observe,0x389e43u,checked,count);
            compare_flags(c.abi,count,2u);
        }while(u32(c.memory,checked)<2u);
        const auto draining=u16(c.memory,flags_address)&0x2000u;
        logic_flags(c.abi,draining,2u);
        if(draining)break;
        edi=(u32(c.memory,esi+0x194u)+u32(c.memory,esi+0x190u))&1u;ebx=0;
        logic_flags(c.abi,0u,4u);
        do {
            c.push(0x389e65u,edi);ecx=esi;
            c.push(0x389e68u,0x389e6du);
            stage_packets(c);
            logic_flags(c.abi,eax,4u);
            if(!eax) {
                store(c.memory,c.observe,0x389e81u,rescan,0u);
                break;
            }
            store(c.memory,c.observe,0x389e71u,result,u32(c.memory,result)|2u);
            edi=(edi-1u)&1u;
            compare_flags(c.abi,++ebx,2u);
        }while(ebx<2u);
        compare_flags(c.abi,u32(c.memory,rescan),0u);
    }while(u32(c.memory,rescan));
    eax=u32(c.memory,esi+0x80u);
    const auto notify=u8(c.memory,eax+0xbu)&0x40u;
    logic_flags(c.abi,notify);
    edi=c.pop();ebx=c.pop();
    if(notify) {
        ecx=esi;
        c.push(0x389e9fu,0x389ea4u);
        c.owner(0x389e9fu,0x389bc6u,0u);
    }
    ecx=scope;
    c.push(0x389ea7u,0x389eacu);
    sdk_stop::leave_device_scope(c);
    eax=u32(c.memory,result);
    esi=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi);
}

// One free entry becomes a queued entry. The original code pins the
// caller's sample range before putting that entry on the active list.
inline void queue_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38a086u,ebp);ebp=esp;esp-=0x10u;
    const auto voice=ebp-4u,result=ebp-8u,scope=ebp-0x10u;
    store(c.memory,c.observe,0x38a08cu,scope+4u,0u);
    logic_flags(c.abi,0u,4u);
    c.push(0x38a090u,esi);c.push(0x38a091u,u32(c.memory,ebp+8u));
    esi=ecx;
    store(c.memory,c.observe,0x38a096u,voice,esi);
    c.push(0x38a099u,0x38a09eu);
    reset_packet(c);
    ecx=esi+0x12u;
    const auto draining=u16(c.memory,ecx)&0x2000u;
    logic_flags(c.abi,draining,2u);
    if(!draining) {
        low16(edx,0xf7ffu);
        c.push(0x38a0acu,0x38a0b1u);
        update_voice_flags<false>(c);
        eax=u32(c.memory,esi);
        c.push(0x38a0b3u,3u);ecx=esi;
        c.push(0x38a0b7u,0x38a0bau);
        c.owner(0x38a0b7u,u32(c.memory,eax+0x20u),4u);
        eax=u32(c.memory,esi);
        c.push(0x38a0bcu,1u);ecx=esi;
        c.push(0x38a0c0u,0x38a0c3u);
        c.owner(0x38a0c0u,u32(c.memory,eax+0x20u),4u);
    }
    ecx=esi;
    c.push(0x38a0c5u,0x38a0cau);
    activate_voice(c);
    logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x38a0ccu,result,eax);
    if(!(eax&0x80000000u)) {
        c.push(0x38a0d1u,ebx);c.push(0x38a0d2u,edi);ecx=scope;
        c.push(0x38a0d6u,0x38a0dbu);
        sdk_stop::enter_device_scope(c);
        c.push(0x38a0dbu,u32(c.memory,esi+0xb0u));
        c.push(0x38a0e1u,0x38a0e6u);
        unlink_packet(c);
        ecx=scope;ebx=eax;
        c.push(0x38a0ebu,0x38a0f0u);
        sdk_stop::leave_device_scope(c);
        esi=u32(c.memory,ebp+8u);
        c.push(0x38a0f3u,6u);eax=ebx+8u;ecx=c.pop();edi=eax;
        const auto step=(c.abi.eflags&0x400u)?-4u:4u;
        while(ecx) {
            store(c.memory,c.observe,0x38a0fbu,edi,u32(c.memory,esi));
            esi+=step;edi+=step;--ecx;
        }
        store(c.memory,c.observe,0x38a0fdu,ebx+0x20u,0u);
        logic_flags(c.abi,0u,4u);
        c.push(0x38a101u,0u);
        store(c.memory,c.observe,0x38a103u,ebx+0x24u,packet_pending);
        c.push(0x38a10au,u32(c.memory,ebx+0xcu));
        c.push(0x38a10du,u32(c.memory,eax));
        c.push(0x38a10fu,0x38a115u);
        c.owner(0x38a10fu,u32(c.memory,0x41b7c0u),12u);
        ecx=scope;
        c.push(0x38a118u,0x38a11du);
        sdk_stop::enter_device_scope(c);
        esi=u32(c.memory,voice);eax=esi+0xa8u;
        store(c.memory,c.observe,0x38a126u,ebx,eax);
        eax=u32(c.memory,eax+4u);
        store(c.memory,c.observe,0x38a12bu,ebx+4u,eax);
        store(c.memory,c.observe,0x38a12eu,eax,ebx);
        eax=u32(c.memory,ebx);ecx=scope;
        store(c.memory,c.observe,0x38a135u,eax+4u,ebx);
        c.push(0x38a138u,0x38a13du);
        sdk_stop::leave_device_scope(c);
        const auto paused=u8(c.memory,esi+0x12u)&0x20u;
        logic_flags(c.abi,paused);
        edi=c.pop();ebx=c.pop();
        if(!paused) {
            ecx=esi;
            c.push(0x38a147u,0x38a14cu);
            service_packets(c);
        }
    }
    eax=u32(c.memory,result);
    esi=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,4u);
}

inline void process_stream(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x384e05u,ebp);ebp=esp;
    c.push(0x384e08u,ecx);c.push(0x384e09u,ebx);
    c.push(0x384e0au,0x384e0fu);
    acquire_sdk_exclusion(c);
    const auto disabled=u32(c.memory,sdk_stop::sdk_disabled);
    compare_flags(c.abi,disabled,0u);
    ebx=eax&0xffu;
    if(!disabled) {
        c.push(0x384e31u,esi);
        esi=u32(c.memory,ebp+8u);ecx=u32(c.memory,esi+0x24u);
        c.push(0x384e38u,edi);eax=ebp-4u;
        c.push(0x384e3cu,eax);c.push(0x384e3du,0x384e42u);
        source_stop::query_stream_status(c);
        edi=eax;
        logic_flags(c.abi,edi,4u);
        if(!(edi&0x80000000u)) {
            const auto ready=u8(c.memory,ebp-4u)&1u;
            logic_flags(c.abi,ready);
            if(!ready)edi=0x88780032u;
            logic_flags(c.abi,edi,4u);
            if(!(edi&0x80000000u)) {
                c.push(0x384e57u,u32(c.memory,ebp+0xcu));ecx=u32(c.memory,esi+0x24u);
                c.push(0x384e5du,0x384e62u);
                queue_packet(c);
                edi=eax;
            }
        }
    }
    logic_flags(c.abi,ebx,4u);
    if(ebx)release_sdk_exclusion(c,disabled?0x384e1fu:0x384e68u,disabled?0x384e24u:0x384e6du);
    if(disabled)eax=sdk_stop::failed;
    else {eax=edi;edi=c.pop();esi=c.pop();}
    ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,12u);
}
} // namespace halo2::native_tu15_sound::sdk_packet

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> sdk_packet_kernels() {
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x383d40u,run<sdk_packet::unlink_packet>,{0xffu,0u,0xffu}},
        {0x384d1cu,run<sdk_packet::discontinuity_stream>,{0xffu,0u,0xffu},true},
        {0x384e05u,run<sdk_packet::process_stream>,{0xffu,0u,0xffu},true},
        {0x38946au,run<sdk_packet::reset_packet>,{0xffu,0u,0xffu}},
        {0x3894e7u,run<sdk_packet::notifier_complete>,{0xffu,0u,0xffu}},
        {0x389540u,run<sdk_packet::has_pending_packet>,{0xffu,0u,0xffu}},
        {0x389ae9u,run<sdk_packet::stage_packets>,{0xffu,0u,0xffu},true},
        {0x389beeu,run<sdk_packet::discontinuity_voice>,{0xffu,0u,0xffu},true},
        {0x389dceu,run<sdk_packet::service_packets>,{0xffu,0u,0xffu},true},
        {0x38a086u,run<sdk_packet::queue_packet>,{0xffu,0u,0xffu},true},
        {0x38a99eu,run<sdk_packet::update_voice_flags<true>>,{0xffu,0u,0xffu}},
        {0x38a9c4u,run<sdk_packet::reset_notifiers>,{0xffu,0u,0xffu}},
        {0x38bb54u,run<sdk_packet::assign_notifiers>,{0xffu,0u,0xffu}},
        {0x38bb72u,run<sdk_packet::bind_stream_notifiers>,{0xffu,0u,0xffu}},
        {0x38bb89u,run<sdk_packet::activate_voice>,{0xffu,0u,0xffu},true},
        {0x38c5cau,run<sdk_packet::update_voice_flags<false>>,{0xffu,0u,0xffu}},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
