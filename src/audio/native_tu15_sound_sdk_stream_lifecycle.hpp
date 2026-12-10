#pragma once

#include "audio/native_tu15_sound_sdk_packet.hpp"
#include "audio/native_tu15_sound_sdk_packet_dma.hpp"
#include "audio/native_tu15_sound_sdk_frontend_dpc.hpp"
#include "audio/native_tu15_sound_sdk_voice_unlink.hpp"

namespace halo2::native_tu15_sound::sdk_stream_lifecycle {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;
using sdk_packet_dma::save_flags;

// 388BC2 publishes immediate callbacks once. A repeated opcode updates
// that callback's arguments without inserting a duplicate list node.
inline void enqueue_immediate(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x388bc2u);eax=argument(c.memory,c.abi,0);
    c.visit(0x388bc6u);const auto queued=u8(c.memory,eax+8u)&2u;logic_flags(c.abi,queued);
    c.visit(0x388bcau);
    if(!queued) {
        Flags flags;
        c.visit(0x388bccu);ecx=flags.plus(ecx,0x4b0u,4u);save_flags(c,flags);
        c.visit(0x388bd2u);store(c.memory,c.observe,0x388bd2u,eax,ecx);
        c.visit(0x388bd4u);ecx=u32(c.memory,ecx+4u);
        c.visit(0x388bd7u);store(c.memory,c.observe,0x388bd7u,eax+4u,ecx);
        c.visit(0x388bdau);store(c.memory,c.observe,0x388bdau,ecx,eax);
        c.visit(0x388bdcu);ecx=u32(c.memory,eax);
        c.visit(0x388bdeu);store(c.memory,c.observe,0x388bdeu,ecx+4u,eax);
    }
    c.visit(0x388be1u);eax=0;logic_flags(c.abi,eax,4u);
    c.visit(0x388be3u);eax=1;logic_flags(c.abi,eax,4u);
    c.visit(0x388be4u);pop_return(c.memory,c.abi,4u);
}

inline void cancel_notification(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x389148u);c.push(0x389148u,ebp);
    c.visit(0x389149u);ebp=esp;
    c.visit(0x38914bu);c.push(0x38914bu,ecx);
    c.visit(0x38914cu);c.push(0x38914cu,ecx);
    const auto scope=ebp-8u;
    c.visit(0x38914du);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38914du,scope+4u,0u);
    c.visit(0x389151u);c.push(0x389151u,esi);
    c.visit(0x389152u);c.push(0x389152u,edi);
    c.visit(0x389153u);edi=ecx;
    c.visit(0x389155u);ecx=scope;
    c.visit(0x389158u);c.push(0x389158u,0x38915du);sdk_stop::enter_device_scope(c);
    c.visit(0x38915du);esi=u32(c.memory,ebp+8u);
    c.visit(0x389160u);eax=u32(c.memory,esi+8u);
    c.visit(0x389163u);logic_flags(c.abi,eax&2u);
    c.visit(0x389165u);
    if(eax&2u) {
        c.visit(0x389167u);logic_flags(c.abi,eax&1u);
        c.visit(0x389169u);c.push(0x389169u,esi);
        c.visit(0x38916au);
        if(eax&1u) {
            c.visit(0x38916cu);c.push(0x38916cu,0x389171u);sdk_packet::unlink_packet(c);
            c.visit(0x389171u);
        } else {
            c.visit(0x389173u);ecx=edi;
            c.visit(0x389175u);c.push(0x389175u,0x38917au);c.owner(0x389175u,0x388be7u,4u);
        }
    }
    c.visit(0x38917au);const auto flags=u32(c.memory,esi+8u)&0xfffffffdu;
    logic_flags(c.abi,flags,4u);store(c.memory,c.observe,0x38917au,esi+8u,flags);
    c.visit(0x38917eu);ecx=scope;
    c.visit(0x389181u);c.push(0x389181u,0x389186u);sdk_stop::leave_device_scope(c);
    c.visit(0x389186u);edi=c.pop();
    c.visit(0x389187u);esi=c.pop();
    c.visit(0x389188u);esp=ebp;ebp=c.pop();
    c.visit(0x389189u);pop_return(c.memory,c.abi,4u);
}

inline void enqueue_notification(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x389325u);c.push(0x389325u,ebp);
    c.visit(0x389326u);ebp=esp;
    c.visit(0x389328u);c.push(0x389328u,ecx);
    c.visit(0x389329u);c.push(0x389329u,ecx);
    const auto scope=ebp-8u;
    c.visit(0x38932au);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38932au,scope+4u,0u);
    c.visit(0x38932eu);c.push(0x38932eu,esi);
    c.visit(0x38932fu);c.push(0x38932fu,edi);
    c.visit(0x389330u);edi=ecx;
    c.visit(0x389332u);ecx=scope;
    c.visit(0x389335u);c.push(0x389335u,0x38933au);sdk_stop::enter_device_scope(c);
    c.visit(0x38933au);esi=u32(c.memory,ebp+8u);
    c.visit(0x38933du);const auto immediate=u8(c.memory,esi+8u)&1u;logic_flags(c.abi,immediate);
    c.visit(0x389341u);ecx=edi;
    c.visit(0x389343u);c.push(0x389343u,esi);
    c.visit(0x389344u);
    if(immediate) {
        c.visit(0x389346u);c.push(0x389346u,0x38934bu);enqueue_immediate(c);
        c.visit(0x38934bu);
    } else {
        c.visit(0x38934du);c.push(0x38934du,0x389352u);c.owner(0x38934du,0x3891fau,4u);
    }
    c.visit(0x389352u);edi=eax;
    c.visit(0x389354u);logic_flags(c.abi,edi,4u);
    c.visit(0x389356u);
    if(edi) {
        c.visit(0x389358u);const auto flags=u32(c.memory,esi+8u)|2u;
        logic_flags(c.abi,flags,4u);store(c.memory,c.observe,0x389358u,esi+8u,flags);
    }
    c.visit(0x38935cu);ecx=scope;
    c.visit(0x38935fu);c.push(0x38935fu,0x389364u);sdk_stop::leave_device_scope(c);
    c.visit(0x389364u);eax=edi;
    c.visit(0x389366u);edi=c.pop();
    c.visit(0x389367u);esi=c.pop();
    c.visit(0x389368u);esp=ebp;ebp=c.pop();
    c.visit(0x389369u);pop_return(c.memory,c.abi,4u);
}

// 4212C0's notification slots address fixed callback records in the
// stream voice. Commands are queued or cancelled through those records.
inline void schedule_voice_notification(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0);edx=argument(c.memory,c.abi,1);
    Flags flags;flags.load(c.abi.eflags);eax=flags.shift(eax,5u,4u);save_flags(c,flags);
    eax+=ecx+0xd0u;
    store(c.memory,c.observe,0x3899ceu,eax+0x18u,edx);
    edx=argument(c.memory,c.abi,2);store(c.memory,c.observe,0x3899d5u,eax+0x1cu,edx);
    edx=argument(c.memory,c.abi,3);store(c.memory,c.observe,0x3899dcu,eax+0x14u,edx);
    ecx=u32(c.memory,ecx+8u);
    c.push(0x3899e2u,eax);c.push(0x3899e3u,0x3899e8u);enqueue_notification(c);
    pop_return(c.memory,c.abi,16u);
}

inline void cancel_voice_notification(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;flags.load(c.abi.eflags);eax=flags.shift(argument(c.memory,c.abi,0),5u,4u);save_flags(c,flags);
    eax+=ecx+0xd0u;ecx=u32(c.memory,ecx+8u);
    c.push(0x3899fcu,eax);c.push(0x3899fdu,0x389a02u);cancel_notification(c);
    pop_return(c.memory,c.abi,4u);
}

inline void reserve_pause_slots(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x388defu);edx=argument(c.memory,c.abi,0);
    c.visit(0x388df3u);edx=u8(c.memory,edx+0x64u);
    c.visit(0x388df7u);ecx=flags.plus(ecx,0x53cu,4u);save_flags(c,flags);
    c.visit(0x388dfdu);c.push(0x388dfdu,esi);
    c.visit(0x388dfeu);esi=u32(c.memory,ecx);
    c.visit(0x388e00u);edx=flags.plus(edx,esi,4u);save_flags(c,flags);
    c.visit(0x388e02u);eax=0;logic_flags(c.abi,0u,4u);
    c.visit(0x388e04u);compare_flags(c.abi,edx,0x1du);
    c.visit(0x388e07u);esi=c.pop();
    c.visit(0x388e08u);
    if(edx<=0x1du) {
        c.visit(0x388e11u);store(c.memory,c.observe,0x388e11u,ecx,edx);
    } else {
        c.visit(0x388e0au);eax=0x88780032u;
        c.visit(0x388e0fu);
    }
    c.visit(0x388e13u);pop_return(c.memory,c.abi,4u);
}

inline void release_pause_slots(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x388e16u);eax=argument(c.memory,c.abi,0);
    c.visit(0x388e1au);eax=u8(c.memory,eax+0x64u);
    c.visit(0x388e1eu);
    Flags flags;const auto count=flags.minus(u32(c.memory,ecx+0x53cu),eax,4u);save_flags(c,flags);
    store(c.memory,c.observe,0x388e1eu,ecx+0x53cu,count);
    c.visit(0x388e24u);pop_return(c.memory,c.abi,4u);
}

// Retain exactly the requested 0x0444 bits. The APU is updated when
// their aggregate changes on an active voice, rather than per flag.
inline void commit_voice_state(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38b2dau);c.push(0x38b2dau,ebp);
    c.visit(0x38b2dbu);ebp=esp;
    c.visit(0x38b2ddu);esp=flags.minus(esp,0xcu,4u);save_flags(c,flags);
    const auto scope=ebp-0xcu,result=ebp-4u,request=ebp+8u;
    c.visit(0x38b2e0u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38b2e0u,result,0u);
    c.visit(0x38b2e4u);store(c.memory,c.observe,0x38b2e4u,scope+4u,0u);
    c.visit(0x38b2e8u);c.push(0x38b2e8u,ebx);
    c.visit(0x38b2e9u);c.push(0x38b2e9u,esi);
    c.visit(0x38b2eau);esi=ecx;
    c.visit(0x38b2ecu);c.push(0x38b2ecu,edi);
    c.visit(0x38b2edu);ecx=scope;
    c.visit(0x38b2f0u);c.push(0x38b2f0u,0x38b2f5u);sdk_stop::enter_device_scope(c);
    c.visit(0x38b2f5u);eax=0;logic_flags(c.abi,0u,4u);
    c.visit(0x38b2f7u);edi=esi+0x12u;
    c.visit(0x38b2fau);low16(eax,u16(c.memory,edi));
    c.visit(0x38b2fdu);ebx=0x444u;
    c.visit(0x38b302u);const auto desired=u32(c.memory,request)&ebx;
    logic_flags(c.abi,desired,4u);store(c.memory,c.observe,0x38b302u,request,desired);
    c.visit(0x38b305u);eax&=ebx;logic_flags(c.abi,eax,4u);
    c.visit(0x38b307u);compare_flags(c.abi,eax,u32(c.memory,request));
    c.visit(0x38b30au);
    if(!(c.abi.eflags&0x40u)) {
        c.visit(0x38b310u);eax=u32(c.memory,request);
        c.visit(0x38b313u);ecx=0;logic_flags(c.abi,0u,4u);
        c.visit(0x38b315u);low8(ecx,u8(c.memory,edi));
        c.visit(0x38b317u);eax&=0x40u;logic_flags(c.abi,eax,4u);
        c.visit(0x38b31au);ecx&=0x40u;logic_flags(c.abi,ecx,4u);
        c.visit(0x38b31du);compare_flags(c.abi,eax,ecx);
        c.visit(0x38b31fu);
        if(eax!=ecx) {
            c.visit(0x38b321u);logic_flags(c.abi,eax,4u);
            c.visit(0x38b323u);ecx=u32(c.memory,esi+8u);
            c.visit(0x38b326u);c.push(0x38b326u,esi);
            c.visit(0x38b327u);
            if(eax) {
                c.visit(0x38b329u);c.push(0x38b329u,0x38b32eu);reserve_pause_slots(c);
                c.visit(0x38b32eu);store(c.memory,c.observe,0x38b32eu,result,eax);
                c.visit(0x38b331u);
            } else {
                c.visit(0x38b333u);c.push(0x38b333u,0x38b338u);release_pause_slots(c);
            }
        }
        c.visit(0x38b338u);low16(ecx,u16(c.memory,edi));
        c.visit(0x38b33bu);eax=u32(c.memory,request);
        c.visit(0x38b33eu);low16(ecx,ecx&ebx);logic_flags(c.abi,ecx,2u);
        c.visit(0x38b341u);low16(ecx,flags.minus(0,ecx,2u));save_flags(c,flags);
        c.visit(0x38b344u);ecx=flags.borrow(ecx,ecx,4u);save_flags(c,flags);
        c.visit(0x38b346u);edx=0;logic_flags(c.abi,0u,4u);
        c.visit(0x38b348u);ecx=flags.minus(0,ecx,4u);save_flags(c,flags);
        c.visit(0x38b34au);logic_flags(c.abi,eax,4u);
        c.visit(0x38b34cu);edx=unsigned(eax!=0);
        c.visit(0x38b34fu);compare_flags(c.abi,ecx,edx);
        c.visit(0x38b351u);
        if(ecx!=edx) {
            c.visit(0x38b353u);low8(ecx,u8(c.memory,edi));
            c.visit(0x38b355u);low8(ecx,ecx&3u);logic_flags(c.abi,ecx);
            c.visit(0x38b358u);compare_flags(c.abi,ecx,3u,1u);
            c.visit(0x38b35bu);
            if((ecx&0xffu)==3u) {
                c.visit(0x38b35du);ecx=u8(c.memory,esi+0x64u);
                c.visit(0x38b361u);eax=flags.minus(0,eax,4u);save_flags(c,flags);
                c.visit(0x38b363u);eax=flags.borrow(eax,eax,4u);save_flags(c,flags);
                c.visit(0x38b365u);eax&=0x40000u;logic_flags(c.abi,eax,4u);
                do {
                    c.visit(0x38b36au);edx=u32(c.memory,0xfe820010u);
                    c.visit(0x38b370u);edx=flags.right(edx,2u,4u,false);save_flags(c,flags);
                    c.visit(0x38b373u);compare_flags(c.abi,edx,ecx);
                    c.visit(0x38b375u);
                }while(edx<ecx);
                c.visit(0x38b377u);edx=0;logic_flags(c.abi,0u,4u);
                c.visit(0x38b379u);logic_flags(c.abi,ecx,4u);
                c.visit(0x38b37bu);
                if(ecx) {
                    c.visit(0x38b37du);eax&=0xffff0000u;logic_flags(c.abi,eax,4u);
                    c.visit(0x38b382u);ecx=esi+0xcu;
                    do {
                        c.visit(0x38b385u);ebx=u16(c.memory,ecx);
                        c.visit(0x38b388u);ebx|=eax;logic_flags(c.abi,ebx,4u);
                        c.visit(0x38b38au);store(c.memory,c.observe,0x38b38au,0xfe820140u,ebx);
                        c.visit(0x38b390u);ebx=u8(c.memory,esi+0x64u);
                        c.visit(0x38b394u);++edx;
                        c.visit(0x38b395u);++ecx;
                        c.visit(0x38b396u);++ecx;
                        c.visit(0x38b397u);compare_flags(c.abi,edx,ebx);
                        c.visit(0x38b399u);
                    }while(edx<ebx);
                }
            }
        }
        c.visit(0x38b39bu);low16(edx,0xfbbbu);
        c.visit(0x38b39fu);ecx=edi;
        c.visit(0x38b3a1u);c.push(0x38b3a1u,0x38b3a6u);sdk_packet::update_voice_flags<false>(c);
        c.visit(0x38b3a6u);edx=u32(c.memory,request);
        c.visit(0x38b3a9u);c.push(0x38b3a9u,0x38b3aeu);sdk_packet::update_voice_flags<true>(c);
    }
    c.visit(0x38b3aeu);ecx=scope;
    c.visit(0x38b3b1u);c.push(0x38b3b1u,0x38b3b6u);sdk_stop::leave_device_scope(c);
    c.visit(0x38b3b6u);eax=u32(c.memory,result);
    c.visit(0x38b3b9u);edi=c.pop();
    c.visit(0x38b3bau);esi=c.pop();
    c.visit(0x38b3bbu);ebx=c.pop();
    c.visit(0x38b3bcu);esp=ebp;ebp=c.pop();
    c.visit(0x38b3bdu);pop_return(c.memory,c.abi,4u);
}

inline void poll_voice_stop(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38b286u,ebp);ebp=esp;c.push(0x38b289u,ecx);c.push(0x38b28au,ecx);
    c.push(0x38b28bu,esi);eax=ebp-8u;c.push(0x38b28fu,eax);esi=ecx;
    c.push(0x38b292u,0x38b298u);c.owner(0x38b292u,u32(c.memory,0x41b668u),4u);
    low16(eax,u16(c.memory,esi+0x12u)&0x8001u);
    compare_flags(c.abi,eax,0x8001u,2u);
    if((eax&0xffffu)==0x8001u) {
        const auto start=std::uint64_t(u32(c.memory,esi+0x78u))|(std::uint64_t(u32(c.memory,esi+0x7cu))<<32u);
        const auto deadline=start+0x4c4b40u;
        ecx=std::uint32_t(deadline);eax=std::uint32_t(deadline>>32u);edx=u32(c.memory,ebp-4u);
        compare_flags(c.abi,edx,eax);
        bool expired=std::bit_cast<std::int32_t>(edx)>std::bit_cast<std::int32_t>(eax);
        if(edx==eax) {
            eax=u32(c.memory,ebp-8u);compare_flags(c.abi,eax,ecx);
            expired=eax>=ecx;
        }
        if(expired) {
            ecx=esi;c.push(0x38b2c7u,0x38b2ccu);c.owner(0x38b2c7u,0x38b19du,0u);
        }
    } else {
        eax=u32(c.memory,esi);c.push(0x38b2d0u,0u);ecx=esi;
        c.push(0x38b2d4u,0x38b2d7u);c.owner(0x38b2d4u,u32(c.memory,eax+0x20u),4u);
    }
    esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi);
}

inline void wait_for_voice_stop(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38beeeu);c.push(0x38beeeu,esi);
    c.visit(0x38beefu);esi=ecx;
    c.visit(0x38bef1u);const auto allocated=u8(c.memory,esi+0x12u)&1u;logic_flags(c.abi,allocated);
    c.visit(0x38bef5u);
    if(allocated) {
        c.visit(0x38bef7u);
        for(;;) {
            c.visit(0x38bf00u);const auto stopping=u16(c.memory,esi+0x12u)&0x8000u;logic_flags(c.abi,stopping,2u);
            c.visit(0x38bf06u);
            if(!stopping)break;
            c.visit(0x38bef9u);ecx=esi;
            c.visit(0x38befbu);c.push(0x38befbu,0x38bf00u);poll_voice_stop(c);
        }
    }
    c.visit(0x38bf08u);esi=c.pop();
    c.visit(0x38bf09u);pop_return(c.memory,c.abi);
}

// The started voice moves to the hardware-stop state before it can
// publish the deferred stop callback or release a linked mix input.
inline void stop_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38bfd8u);c.push(0x38bfd8u,ebp);
    c.visit(0x38bfd9u);ebp=esp;
    c.visit(0x38bfdbu);c.push(0x38bfdbu,ecx);
    c.visit(0x38bfdcu);c.push(0x38bfdcu,ecx);
    c.visit(0x38bfddu);c.push(0x38bfddu,ebx);
    c.visit(0x38bfdeu);c.push(0x38bfdeu,esi);
    c.visit(0x38bfdfu);c.push(0x38bfdfu,edi);
    c.visit(0x38bfe0u);esi=ecx;
    c.visit(0x38bfe2u);edi=esi+0x12u;
    c.visit(0x38bfe5u);eax=u16(c.memory,edi);
    c.visit(0x38bfe8u);eax&=0xffffffbfu;logic_flags(c.abi,eax,4u);
    c.visit(0x38bfebu);ebx=0;logic_flags(c.abi,0u,4u);
    const auto scope=ebp-8u,request=ebp+8u;
    c.visit(0x38bfedu);c.push(0x38bfedu,eax);
    c.visit(0x38bfeeu);store(c.memory,c.observe,0x38bfeeu,scope+4u,ebx);
    c.visit(0x38bff1u);c.push(0x38bff1u,0x38bff6u);commit_voice_state(c);
    c.visit(0x38bff6u);low8(eax,u8(c.memory,edi));
    c.visit(0x38bff8u);low8(eax,eax&3u);logic_flags(c.abi,eax);
    c.visit(0x38bffau);compare_flags(c.abi,eax,3u,1u);
    c.visit(0x38bffcu);
    if((eax&0xffu)==3u) {
        c.visit(0x38c002u);ecx=scope;
        c.visit(0x38c005u);c.push(0x38c005u,0x38c00au);sdk_stop::enter_device_scope(c);
        c.visit(0x38c00au);eax=u32(c.memory,esi+8u);
        c.visit(0x38c00du);const auto incremented=flags.plus(u32(c.memory,eax+0x84u),1u,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x38c00du,eax+0x84u,incremented);
        c.visit(0x38c014u);low16(edx,0x3111u);
        c.visit(0x38c018u);ecx=edi;
        c.visit(0x38c01au);c.push(0x38c01au,0x38c01fu);sdk_packet::update_voice_flags<false>(c);
        c.visit(0x38c01fu);const auto state=u16(c.memory,esi+0x16u)&0xfd7fu;logic_flags(c.abi,state,2u);
        store16(c.memory,c.observe,0x38c01fu,esi+0x16u,state);
        c.visit(0x38c025u);const auto slot=u8(c.memory,esi+0x65u);compare_flags(c.abi,slot,3u,1u);
        c.visit(0x38c029u);
        if(slot<3u) {
            c.visit(0x38c02bu);low16(edx,0x8000u);
            c.visit(0x38c02fu);c.push(0x38c02fu,0x38c034u);sdk_packet::update_voice_flags<true>(c);
            c.visit(0x38c034u);eax=u8(c.memory,esi+0x64u);
            c.visit(0x38c038u);ecx=eax*3u;
            do {
                c.visit(0x38c03bu);edx=u32(c.memory,0xfe820010u);
                c.visit(0x38c041u);edx=flags.right(edx,2u,4u,false);save_flags(c,flags);
                c.visit(0x38c044u);compare_flags(c.abi,edx,ecx);
                c.visit(0x38c046u);
            }while(edx<ecx);
            c.visit(0x38c048u);edx=0;logic_flags(c.abi,0u,4u);
            c.visit(0x38c04au);compare_flags(c.abi,eax,ebx);
            c.visit(0x38c04cu);
            if(eax>ebx) {
                c.visit(0x38c04eu);eax=esi+0xcu;
                do {
                    c.visit(0x38c051u);compare_flags(c.abi,edx,ebx);
                    c.visit(0x38c053u);ecx=u16(c.memory,eax);
                    c.visit(0x38c056u);store(c.memory,c.observe,0x38c056u,0xfe8202f8u,ecx);
                    c.visit(0x38c05cu);ecx=u32(c.memory,esi+0x14u);
                    c.visit(0x38c05fu);
                    if(edx!=ebx) {c.visit(0x38c061u);ecx|=0x400000u;logic_flags(c.abi,ecx,4u);}
                    c.visit(0x38c067u);store(c.memory,c.observe,0x38c067u,0xfe820304u,ecx);
                    c.visit(0x38c06du);ecx=u16(c.memory,eax);
                    c.visit(0x38c070u);store(c.memory,c.observe,0x38c070u,0xfe820128u,ecx);
                    c.visit(0x38c076u);ecx=u8(c.memory,esi+0x64u);
                    c.visit(0x38c07au);++edx;
                    c.visit(0x38c07bu);++eax;
                    c.visit(0x38c07cu);++eax;
                    c.visit(0x38c07du);compare_flags(c.abi,edx,ecx);
                    c.visit(0x38c07fu);
                }while(edx<ecx);
            }
        }
        c.visit(0x38c081u);eax=u32(c.memory,esi+8u);
        c.visit(0x38c084u);const auto active=flags.minus(u32(c.memory,eax+0x84u),1u,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x38c084u,eax+0x84u,active);
        c.visit(0x38c08bu);eax=esi+0x78u;
        c.visit(0x38c08eu);c.push(0x38c08eu,eax);
        c.visit(0x38c08fu);c.push(0x38c08fu,0x38c095u);c.owner(0x38c08fu,u32(c.memory,0x41b668u),4u);
        c.visit(0x38c095u);const auto mode=u32(c.memory,request);compare_flags(c.abi,mode,ebx);
        c.visit(0x38c098u);
        if(mode==ebx) {
            c.visit(0x38c09au);eax=u32(c.memory,esi);
            c.visit(0x38c09cu);c.push(0x38c09cu,ebx);
            c.visit(0x38c09du);c.push(0x38c09du,ebx);
            c.visit(0x38c09eu);c.push(0x38c09eu,ebx);
            c.visit(0x38c09fu);c.push(0x38c09fu,ebx);
            c.visit(0x38c0a0u);ecx=esi;
            c.visit(0x38c0a2u);c.push(0x38c0a2u,0x38c0a5u);c.owner(0x38c0a2u,u32(c.memory,eax+0x1cu),16u);
        }
        c.visit(0x38c0a5u);eax=u32(c.memory,esi+0x70u);
        c.visit(0x38c0a8u);eax=u32(c.memory,eax+0xb0u);
        c.visit(0x38c0aeu);compare_flags(c.abi,eax,ebx);
        c.visit(0x38c0b0u);
        if(eax!=ebx) {
            c.visit(0x38c0b2u);ecx=u32(c.memory,eax+0x20u);
            c.visit(0x38c0b5u);compare_flags(c.abi,ecx,ebx);
            c.visit(0x38c0b7u);
            if(ecx!=ebx) {
                c.visit(0x38c0b9u);eax=u32(c.memory,ecx+0x80u);
                c.visit(0x38c0bfu);const auto linked=u32(c.memory,eax+8u)&0x82000u;logic_flags(c.abi,linked,4u);
                c.visit(0x38c0c6u);
                if(linked) {
                    c.visit(0x38c0c8u);edi=ecx+0x44u;
                    c.visit(0x38c0cbu);eax=u32(c.memory,edi);
                    c.visit(0x38c0cdu);
                    for(;;) {
                        c.visit(0x38c0dcu);compare_flags(c.abi,eax,edi);
                        c.visit(0x38c0deu);
                        if(eax==edi)break;
                        c.visit(0x38c0cfu);low8(edx,u8(c.memory,eax-0x4au));
                        c.visit(0x38c0d2u);low8(edx,edx&3u);logic_flags(c.abi,edx);
                        c.visit(0x38c0d5u);compare_flags(c.abi,edx,3u,1u);
                        c.visit(0x38c0d8u);
                        if((edx&0xffu)==3u)break;
                        c.visit(0x38c0dau);eax=u32(c.memory,eax);
                    }
                    if(eax==edi) {
                        c.visit(0x38c0e0u);c.push(0x38c0e0u,ebx);
                        c.visit(0x38c0e1u);c.push(0x38c0e1u,0x38c0e6u);c.owner(0x38c0e1u,0x38ceb2u,4u);
                    }
                }
            }
        }
        c.visit(0x38c0e6u);ecx=scope;
        c.visit(0x38c0e9u);c.push(0x38c0e9u,0x38c0eeu);sdk_stop::leave_device_scope(c);
        c.visit(0x38c0eeu);
    } else {
        c.visit(0x38c0f0u);const auto stopping=u16(c.memory,edi)&0x8000u;logic_flags(c.abi,stopping,2u);
        c.visit(0x38c0f5u);
        if(!stopping) {
            c.visit(0x38c0f7u);eax=u32(c.memory,esi);
            c.visit(0x38c0f9u);c.push(0x38c0f9u,ebx);
            c.visit(0x38c0fau);ecx=esi;
            c.visit(0x38c0fcu);c.push(0x38c0fcu,0x38c0ffu);c.owner(0x38c0fcu,u32(c.memory,eax+0x20u),4u);
        }
    }
    c.visit(0x38c0ffu);const auto wait=u32(c.memory,request);compare_flags(c.abi,wait,ebx);
    c.visit(0x38c102u);
    if(wait!=ebx) {
        c.visit(0x38c104u);ecx=esi;
        c.visit(0x38c106u);c.push(0x38c106u,0x38c10bu);wait_for_voice_stop(c);
    }
    c.visit(0x38c10bu);edi=c.pop();
    c.visit(0x38c10cu);esi=c.pop();
    c.visit(0x38c10du);ebx=c.pop();
    c.visit(0x38c10eu);esp=ebp;ebp=c.pop();
    c.visit(0x38c10fu);pop_return(c.memory,c.abi,4u);
}

// The base buffer's vtable addresses notification records at +88, while
// a stream's vtable uses +D0. The queue itself has one shared owner.
inline void schedule_base_notification(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38cbb9u);eax=argument(c.memory,c.abi,0);
    c.visit(0x38cbbdu);edx=argument(c.memory,c.abi,1);
    c.visit(0x38cbc1u);flags.load(c.abi.eflags);eax=flags.shift(eax,5u,4u);save_flags(c,flags);
    c.visit(0x38cbc4u);eax+=ecx+0x88u;
    c.visit(0x38cbcbu);store(c.memory,c.observe,0x38cbcbu,eax+0x18u,edx);
    c.visit(0x38cbceu);edx=argument(c.memory,c.abi,2);
    c.visit(0x38cbd2u);store(c.memory,c.observe,0x38cbd2u,eax+0x1cu,edx);
    c.visit(0x38cbd5u);edx=argument(c.memory,c.abi,3);
    c.visit(0x38cbd9u);store(c.memory,c.observe,0x38cbd9u,eax+0x14u,edx);
    c.visit(0x38cbdcu);ecx=u32(c.memory,ecx+8u);
    c.visit(0x38cbdfu);c.push(0x38cbdfu,eax);
    c.visit(0x38cbe0u);c.push(0x38cbe0u,0x38cbe5u);enqueue_notification(c);
    c.visit(0x38cbe5u);pop_return(c.memory,c.abi,16u);
}

inline void cancel_base_notification(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38cbe8u);eax=argument(c.memory,c.abi,0);
    c.visit(0x38cbecu);flags.load(c.abi.eflags);eax=flags.shift(eax,5u,4u);save_flags(c,flags);
    c.visit(0x38cbefu);eax+=ecx+0x88u;
    c.visit(0x38cbf6u);ecx=u32(c.memory,ecx+8u);
    c.visit(0x38cbf9u);c.push(0x38cbf9u,eax);
    c.visit(0x38cbfau);c.push(0x38cbfau,0x38cbffu);cancel_notification(c);
    c.visit(0x38cbffu);pop_return(c.memory,c.abi,4u);
}

// A ready slot-3 notifier is consumed before the original no-wait stop.
// Re-read the buffer metadata and virtual method after that stop.
inline void service_base_notifier(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38cad7u);c.push(0x38cad7u,ebx);
    c.visit(0x38cad8u);c.push(0x38cad8u,esi);
    c.visit(0x38cad9u);esi=ecx;
    c.visit(0x38cadbu);c.push(0x38cadbu,edi);
    c.visit(0x38cadcu);edi=esi+0x68u;
    c.visit(0x38cadfu);c.push(0x38cadfu,3u);
    c.visit(0x38cae1u);ecx=edi;
    c.visit(0x38cae3u);c.push(0x38cae3u,0x38cae8u);sdk_packet::notifier_complete(c);
    c.visit(0x38cae8u);ebx=eax;
    c.visit(0x38caeau);logic_flags(c.abi,ebx,4u);
    c.visit(0x38caecu);
    if(ebx) {
        c.visit(0x38caeeu);eax=u32(c.memory,edi);
        c.visit(0x38caf0u);c.push(0x38caf0u,0u);
        c.visit(0x38caf2u);ecx=esi;
        c.visit(0x38caf4u);store8(c.memory,c.observe,0x38caf4u,eax+0x3fu,0x80u);
        c.visit(0x38caf8u);c.push(0x38caf8u,0x38cafdu);stop_voice(c);
        c.visit(0x38cafdu);eax=u32(c.memory,esi+0x80u);
        c.visit(0x38cb03u);const auto notify=u8(c.memory,eax+0xau)&4u;logic_flags(c.abi,notify);
        c.visit(0x38cb07u);
        if(notify) {
            c.visit(0x38cb09u);eax=u32(c.memory,esi);
            c.visit(0x38cb0bu);c.push(0x38cb0bu,0u);
            c.visit(0x38cb0du);c.push(0x38cb0du,0u);
            c.visit(0x38cb0fu);c.push(0x38cb0fu,0u);
            c.visit(0x38cb11u);c.push(0x38cb11u,1u);
            c.visit(0x38cb13u);ecx=esi;
            c.visit(0x38cb15u);c.push(0x38cb15u,0x38cb18u);c.owner(0x38cb15u,u32(c.memory,eax+0x1cu),16u);
        }
    }
    c.visit(0x38cb18u);edi=c.pop();
    c.visit(0x38cb19u);esi=c.pop();
    c.visit(0x38cb1au);eax=ebx;
    c.visit(0x38cb1cu);ebx=c.pop();
    c.visit(0x38cb1du);pop_return(c.memory,c.abi);
}

inline void retire_voice_slots(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38997cu,ebx);c.push(0x38997du,esi);c.push(0x38997eu,edi);
    c.push(0x38997fu,1u);esi=ecx;
    c.push(0x389983u,0x389988u);stop_voice(c);
    ebx=0;logic_flags(c.abi,0u,4u);edi=esi+0xd8u;
    do {
        const auto immediate=u8(c.memory,edi)&1u;logic_flags(c.abi,immediate);
        if(immediate) {
            eax=u32(c.memory,esi);c.push(0x389997u,ebx);ecx=esi;
            c.push(0x38999au,0x38999du);c.owner(0x38999au,u32(c.memory,eax+0x20u),4u);
        }
        edi+=0x20u;compare_flags(c.abi,++ebx,6u);
    }while(ebx<6u);
    ecx=esi+0x12u;low16(edx,0x3111u);
    c.push(0x3899adu,0x3899b2u);sdk_packet::update_voice_flags<false>(c);
    edi=c.pop();ecx=esi;esi=c.pop();ebx=c.pop();c.owner(0x3899b7u,0x38ab3eu,0u,true);
}

inline void stop_drained_stream(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3896cbu,esi);c.push(0x3896ccu,edi);edi=0;
    logic_flags(c.abi,0u,4u);c.push(0x3896cfu,edi);esi=ecx;
    c.push(0x3896d2u,0x3896d7u);stop_voice(c);
    eax=u32(c.memory,esi+0x80u);store(c.memory,c.observe,0x3896ddu,esi+0x190u,edi);
    const auto retire=u8(c.memory,eax+0xau)&4u;logic_flags(c.abi,retire);
    if(retire) {
        eax=u32(c.memory,esi);
        c.push(0x3896ebu,edi);c.push(0x3896ecu,edi);c.push(0x3896edu,edi);c.push(0x3896eeu,1u);ecx=esi;
        c.push(0x3896f2u,0x3896f5u);c.owner(0x3896f2u,u32(c.memory,eax+0x1cu),16u);
    }
    edi=c.pop();esi=c.pop();pop_return(c.memory,c.abi);
}

// Abort hardware and queued packets in source order. The caller's
// original interrupt level determines which callbacks can run inline.
inline void stop_stream(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389cdeu,ebp);ebp=esp;esp-=0x10u;
    const auto scope=ebp-0x10u,level=ebp-1u,count=ebp-8u;
    c.push(0x389ce4u,esi);c.push(0x389ce5u,edi);esi=ecx;
    eax=u8(c.memory,c.abi.fs_base+0x24u);edi=0;
    const auto active=u8(c.memory,esi+0x12u)&1u;logic_flags(c.abi,active);
    store8(c.memory,c.observe,0x389cf6u,level,eax);store(c.memory,c.observe,0x389cf9u,scope+4u,edi);
    if(active) {
        ecx=scope;c.push(0x389d05u,0x389d0au);sdk_stop::enter_device_scope(c);
        do {
            eax=u32(c.memory,esi);c.push(0x389d0cu,edi);ecx=esi;
            c.push(0x389d0fu,0x389d12u);c.owner(0x389d0fu,u32(c.memory,eax+0x20u),4u);
            compare_flags(c.abi,++edi,6u);
        }while(edi<6u);
        edi=u32(c.memory,esi+0x190u);c.push(0x389d1eu,ebx);
        store(c.memory,c.observe,0x389d1fu,count,2u);ebx=0x80004004u;
        do {
            c.push(0x389d2bu,ebx);c.push(0x389d2cu,edi);ecx=esi;
            c.push(0x389d2fu,0x389d34u);sdk_packet_dma::complete_buffer(c);
            edi=(edi-1u)&1u;logic_flags(c.abi,edi,4u);
            Flags flags;flags.load(c.abi.eflags);
            const auto left=flags.increment(u32(c.memory,count),4u,true);save_flags(c,flags);
            store(c.memory,c.observe,0x389d38u,count,left);
        }while(u32(c.memory,count));
        edi=0;logic_flags(c.abi,0u,4u);c.push(0x389d3fu,edi);ecx=esi;
        store(c.memory,c.observe,0x389d42u,esi+0x190u,edi);
        c.push(0x389d48u,0x389d4du);stop_voice(c);
        ecx=scope;c.push(0x389d50u,0x389d55u);sdk_stop::leave_device_scope(c);
        ecx=esi;c.push(0x389d57u,0x389d5cu);wait_for_voice_stop(c);
        c.push(0x389d5cu,ebx);eax=esi+0xa8u;c.push(0x389d63u,eax);ecx=esi;
        c.push(0x389d66u,0x389d6bu);sdk_packet_dma::complete_list(c);
        eax=u32(c.memory,esi+0x80u);
        const auto retire=u8(c.memory,eax+0xau)&4u;logic_flags(c.abi,retire);
        ebx=c.pop();
        const auto irql=u8(c.memory,level);
        if(retire) {
            compare_flags(c.abi,irql,0u,1u);ecx=esi;
            if(!irql) {
                c.push(0x389d80u,0x389d85u);retire_voice_slots(c);
            } else {
                eax=u32(c.memory,esi);
                c.push(0x389d89u,edi);c.push(0x389d8au,edi);c.push(0x389d8bu,edi);c.push(0x389d8cu,1u);
                c.push(0x389d8eu,0x389d91u);c.owner(0x389d8eu,u32(c.memory,eax+0x1cu),16u);
            }
        }
        if(!retire||irql)compare_flags(c.abi,irql,0u,1u);
        if(!irql) {
            ecx=esi;c.push(0x389d99u,0x389d9eu);sdk_packet_dma::notify_stream(c);
        } else {
            eax=u32(c.memory,esi);
            c.push(0x389da2u,edi);c.push(0x389da3u,edi);c.push(0x389da4u,edi);c.push(0x389da5u,2u);ecx=esi;
            c.push(0x389da9u,0x389dacu);c.owner(0x389da9u,u32(c.memory,eax+0x1cu),16u);
        }
    }
    const auto keep=u32(c.memory,ebp+8u);
    compare_flags(c.abi,keep,0u);
    if(!keep) {
        const auto flags=u16(c.memory,esi+0x12u)&0xcfffu;
        store16(c.memory,c.observe,0x389db2u,esi+0x12u,flags);logic_flags(c.abi,flags,2u);
    }
    edi=c.pop();esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}

inline void stop_idle_stream(Call &c) {
    const auto pending=u16(c.memory,c.abi.gp[1]+0x12u)&0x8002u;
    logic_flags(c.abi,pending,2u);
    if(!pending) {
        c.push(0x389dc6u,0u);c.push(0x389dc8u,0x389dcdu);stop_stream(c);
    }
    pop_return(c.memory,c.abi);
}

inline void service_voice_notifier(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389eb2u,esi);esi=ecx;c.push(0x389eb5u,edi);edi=esi+0x68u;
    c.push(0x389eb9u,3u);ecx=edi;c.push(0x389ebdu,0x389ec2u);sdk_packet::notifier_complete(c);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        eax=u32(c.memory,edi);store8(c.memory,c.observe,0x389ec8u,eax+0x3fu,0x80u);
        eax=esi+0x12u;
        const auto envelope=u16(c.memory,eax)&0x1000u;logic_flags(c.abi,envelope,2u);
        if(envelope) {
            const auto flags=u16(c.memory,eax)&0xefffu;
            store16(c.memory,c.observe,0x389ed6u,eax,flags);
            low16(ecx,u16(c.memory,eax)|0x2000u);logic_flags(c.abi,ecx&0xffffu,2u);
            store16(c.memory,c.observe,0x389ee3u,eax,ecx);
        }
        c.push(0x389ee6u,1u);ecx=esi;c.push(0x389eeau,0x389eefu);stop_stream(c);
    } else {
        low8(eax,u8(c.memory,esi+0x12u)&3u);compare_flags(c.abi,eax,3u,1u);
        if((eax&0xffu)==3u) {
            ecx=esi;c.push(0x389efcu,0x389f01u);sdk_packet::service_packets(c);
            low8(eax,eax&3u);compare_flags(c.abi,eax,1u,1u);
            if((eax&0xffu)==1u) {
                const auto outstanding=u32(c.memory,esi+0x194u);compare_flags(c.abi,outstanding,0u);
                if(!outstanding) {
                    const auto draining=u16(c.memory,esi+0x12u)&0x2800u;logic_flags(c.abi,draining,2u);
                    if(draining) {
                        ecx=esi;c.push(0x389f1au,0x389f1fu);stop_drained_stream(c);
                    } else {
                        eax=0x400u;
                        const auto starved=u16(c.memory,esi+0x12u)&eax;logic_flags(c.abi,starved,2u);
                        if(!starved) {
                            c.push(0x389f2cu,eax);ecx=esi;
                            c.push(0x389f2fu,0x389f34u);commit_voice_state(c);
                        }
                    }
                }
            }
        }
    }
    eax=1u;logic_flags(c.abi,eax,4u);edi=c.pop();esi=c.pop();pop_return(c.memory,c.abi);
}

// Resolve the voice list and any linked mix input used to start a voice.
inline void choose_voice_list(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38af4du,ebp);ebp=esp;
    eax=u32(c.memory,ecx+0x70u);edx=u32(c.memory,eax+0xb0u);
    c.push(0x38af59u,ebx);ebx=0;compare_flags(c.abi,edx,ebx);
    bool linked=false;
    if(edx) {
        edx=u32(c.memory,edx+0x20u);compare_flags(c.abi,edx,ebx);
        if(edx) {
            c.push(0x38af67u,esi);esi=u32(c.memory,edx+0x70u);
            const auto flags=u32(c.memory,esi+8u)&0x82000u;logic_flags(c.abi,flags,4u);
            esi=c.pop();linked=flags!=0;
        }
    }
    if(linked) {
        eax=u32(c.memory,ebp+8u);store8(c.memory,c.observe,0x38af78u,eax,2u);
        Flags flags;eax=flags.plus(u32(c.memory,ecx+8u),0x498u,4u);save_flags(c,flags);
        edx=u32(c.memory,edx+0x50u);
        const auto same=edx==eax;compare_flags(c.abi,eax,edx);
        eax=u32(c.memory,ebp+0xcu);
        if(same)store(c.memory,c.observe,0x38afbau,eax,0u);
        else {
            edx=flags.plus(edx,0xffffffb4u,4u);save_flags(c,flags);
            store(c.memory,c.observe,0x38af90u,eax,edx);
        }
    } else {
        eax=u32(c.memory,eax+8u);const auto configuration=eax;
        const auto group_two=configuration&0x182000u;logic_flags(c.abi,group_two,4u);
        eax=u32(c.memory,ebp+8u);
        if(group_two)store8(c.memory,c.observe,0x38afa1u,eax,2u);
        else {
            const auto group_one=configuration&0x200010u;logic_flags(c.abi,group_one,4u);
            store8(c.memory,c.observe,group_one?0x38afb0u:0x38afb5u,eax,unsigned(group_one!=0));
        }
        eax=u32(c.memory,ebp+0xcu);store(c.memory,c.observe,0x38afbau,eax,0u);
    }
    ebx=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void start_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38c3e3u,ebp);ebp=esp;esp-=0x1cu;
    const auto scope=ebp-0x1cu,selected=ebp-1u,flags_slot=ebp-0x14u,linked_slot=ebp-0x10u;
    const auto command=ebp-0xcu,index=ebp-8u;
    store(c.memory,c.observe,0x38c3e9u,scope+4u,0u);
    c.push(0x38c3edu,esi);esi=ecx;c.push(0x38c3f0u,edi);edi=esi+0x12u;
    const auto started=u8(c.memory,edi)&2u;logic_flags(c.abi,started);
    store(c.memory,c.observe,0x38c3f7u,flags_slot,edi);
    if(!started) {
        c.push(0x38c400u,0x38c405u);wait_for_voice_stop(c);
        low16(edx,2u);ecx=edi;c.push(0x38c40bu,0x38c410u);sdk_packet::update_voice_flags<true>(c);
        eax=u32(c.memory,esi+0x70u);
        const auto route=u8(c.memory,eax+8u)&0x10u;logic_flags(c.abi,route);
        if(route) {
            ecx=esi;c.push(0x38c41bu,0x38c420u);c.owner(0x38c41bu,0x38c112u,0u);
        }
        eax=u32(c.memory,u32(c.memory,esi+0x70u)+0xb0u);logic_flags(c.abi,eax,4u);
        if(eax) {
            eax=u32(c.memory,eax+0x20u);logic_flags(c.abi,eax,4u);
            if(eax) {
                ecx=u32(c.memory,eax+0x80u);
                const auto linked=u32(c.memory,ecx+8u)&0x82000u;logic_flags(c.abi,linked,4u);
                if(linked) {
                    c.push(0x38c443u,0u);ecx=eax;
                    c.push(0x38c447u,0x38c44cu);c.owner(0x38c447u,0x38ce02u,4u);
                }
            }
        }
        ecx=scope;c.push(0x38c44fu,0x38c454u);sdk_stop::enter_device_scope(c);
        do {eax=u32(c.memory,0xfe820010u)&0xfffffffcu;compare_flags(c.abi,eax,0x80u);}while(eax<0x80u);
        eax=u32(c.memory,esi+8u);
        store(c.memory,c.observe,0x38c466u,eax+0x84u,u32(c.memory,eax+0x84u)+1u);
        ecx=esi+0x68u;c.push(0x38c470u,0x38c475u);sdk_packet::reset_notifiers(c);
        const auto envelope=u8(c.memory,edi)&0x10u;
        const auto selector=u8(c.memory,esi+0x16u);
        const auto updated=envelope?(selector|0x80u):(selector&0x7fu);
        store8(c.memory,c.observe,envelope?0x38c47au:0x38c480u,esi+0x16u,updated);
        logic_flags(c.abi,updated);
        eax=linked_slot;c.push(0x38c487u,eax);eax=selected;c.push(0x38c48bu,eax);ecx=esi;
        c.push(0x38c48eu,0x38c493u);choose_voice_list(c);
        eax=u32(c.memory,linked_slot);logic_flags(c.abi,eax,4u);
        if(eax) {
            ecx=u8(c.memory,eax+0x64u);eax=u16(c.memory,eax+ecx*2u+0xau);
        } else eax=(((u8(c.memory,selected)+1u)<<16u)&0x30000u)|0xffffu;
        ecx=(u16(c.memory,edi)&0x444u)?0x40000u:0u;edx=u8(c.memory,esi+0x64u);
        store(c.memory,c.observe,0x38c4c6u,command,eax);
        eax=edx;c.push(0x38c4cbu,ebx);eax*=7u;
        do {ebx=u32(c.memory,0xfe820010u)>>2u;compare_flags(c.abi,ebx,eax);}while(ebx<eax);
        --edx;store(c.memory,c.observe,0x38c4e5u,index,edx);
        if(edx!=0xffffffffu) {
            ebx=esi+edx*2u+0xcu;edi=0xffff0000u;
            do {
                edx=u16(c.memory,ebx);eax=(u32(c.memory,esi+0x40u)&edi)|edx;ecx=(ecx&edi)|edx;
                const auto channel=u32(c.memory,index);
                store(c.memory,c.observe,0x38c505u,0xfe8202f8u,edx);
                store(c.memory,c.observe,0x38c50bu,0xfe8202fcu,1u);
                edx=u32(c.memory,esi+0x14u);
                if(channel)edx|=0x400000u;
                store(c.memory,c.observe,0x38c520u,index,channel-1u);
                store(c.memory,c.observe,0x38c523u,0xfe820304u,edx);
                edx=u32(c.memory,command);store(c.memory,c.observe,0x38c52cu,0xfe820120u,edx);
                store(c.memory,c.observe,0x38c533u,0xfe820124u,eax);
                ebx-=2u;compare_flags(c.abi,channel-1u,0u);
                store(c.memory,c.observe,0x38c53du,0xfe820140u,ecx);
                store(c.memory,c.observe,0x38c543u,0xfe8202fcu,0u);
                if(!channel)break;
            }while(true);
            edi=u32(c.memory,flags_slot);
        }
        ecx=u32(c.memory,linked_slot);logic_flags(c.abi,ecx,4u);ebx=c.pop();eax=esi+0x4cu;
        if(ecx)ecx+=0x4cu;
        else {
            ecx=u8(c.memory,selected);edx=u32(c.memory,esi+8u);ecx=edx+ecx*8u+0x488u;
        }
        edx=u32(c.memory,ecx);
        store(c.memory,c.observe,0x38c572u,eax,edx);
        store(c.memory,c.observe,0x38c574u,eax+4u,ecx);
        ecx=u32(c.memory,eax);store(c.memory,c.observe,0x38c579u,ecx+4u,eax);
        ecx=u32(c.memory,eax+4u);store(c.memory,c.observe,0x38c57fu,ecx,eax);
        low8(eax,u8(c.memory,selected));store8(c.memory,c.observe,0x38c584u,esi+0x65u,eax);
        do {eax=u32(c.memory,0xfe820010u)&0xfffffffcu;compare_flags(c.abi,eax,0x80u);}while(eax<0x80u);
        esi=u32(c.memory,esi+8u);Flags flags;
        const auto remaining=flags.minus(u32(c.memory,esi+0x84u),1u,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x38c599u,esi+0x84u,remaining);
        ecx=scope;c.push(0x38c5a3u,0x38c5a8u);sdk_stop::leave_device_scope(c);
        low16(eax,u16(c.memory,edi));
    }
    edi=c.pop();esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi);
}

inline void run_stream_callback(Call &c) {
    auto &eax=c.abi.gp[0];
    const auto opcode=argument(c.memory,c.abi,0);
    eax=opcode;compare_flags(c.abi,eax,0u);
    Flags flags;flags.load(c.abi.eflags);
    for(unsigned n=0;n<5u&&eax;++n)eax=flags.increment(eax,4u,true);
    save_flags(c,flags);
    switch(opcode) {
    case 0u:c.push(0x38a225u,0x38a22au);poll_voice_stop(c);break;
    case 1u:c.push(0x38a21eu,0x38a223u);retire_voice_slots(c);break;
    case 2u:c.push(0x38a217u,0x38a21cu);sdk_packet_dma::notify_stream(c);break;
    case 3u:c.push(0x38a210u,0x38a215u);stop_idle_stream(c);break;
    case 4u: {
        c.push(0x38a205u,argument(c.memory,c.abi,1));
        c.push(0x38a209u,0x38a20eu);sdk_stop::flush_voice(c);break;
    }
    case 5u: {
        c.push(0x38a1fau,argument(c.memory,c.abi,1));
        c.push(0x38a1feu,0x38a203u);sdk_stop::control_voice(c);break;
    }
    default:break;
    }
    pop_return(c.memory,c.abi,8u);
}

// Snapshot the immediate callback list under device exclusion. Repeating
// records rejoin the live list before invocation, so callbacks can cancel
// themselves or queue work without changing the traversal of this batch.
inline void run_immediate_callbacks(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x388ccbu,ebp);ebp=esp;esp-=0x10u;
    const auto scope=ebp-0x10u,local=ebp-8u;
    store(c.memory,c.observe,0x388cd1u,scope+4u,0u);logic_flags(c.abi,0u,4u);
    c.push(0x388cd5u,ebx);eax=local;ebx=ecx;c.push(0x388cdbu,edi);ecx=scope;
    store(c.memory,c.observe,0x388cdfu,local+4u,eax);store(c.memory,c.observe,0x388ce2u,local,eax);
    c.push(0x388ce5u,0x388ceau);sdk_stop::enter_device_scope(c);
    edi=ebx+0x4b0u;
    for(;;) {
        eax=u32(c.memory,edi);compare_flags(c.abi,eax,edi);
        if(eax==edi)break;
        c.push(0x388cf2u,eax);eax=local;c.push(0x388cf6u,eax);
        c.push(0x388cf7u,0x388cfcu);sdk_packet_dma::move_to_tail(c);
    }
    c.push(0x388d02u,esi);
    for(;;) {
        c.push(0x388d41u,u32(c.memory,local));
        c.push(0x388d44u,0x388d49u);sdk_packet::unlink_packet(c);
        esi=eax;eax=local;compare_flags(c.abi,esi,eax);
        if(esi==eax)break;
        eax=u32(c.memory,esi+8u);logic_flags(c.abi,eax&4u);
        if(eax&4u) {
            store(c.memory,c.observe,0x388d0cu,esi,edi);
            eax=u32(c.memory,edi+4u);
            store(c.memory,c.observe,0x388d11u,esi+4u,eax);store(c.memory,c.observe,0x388d14u,eax,esi);
            eax=u32(c.memory,esi);store(c.memory,c.observe,0x388d18u,eax+4u,esi);
        } else {
            eax&=0xfffffffdu;logic_flags(c.abi,eax,4u);store(c.memory,c.observe,0x388d20u,esi+8u,eax);
        }
        ecx=scope;c.push(0x388d26u,0x388d2bu);sdk_stop::leave_device_scope(c);
        c.push(0x388d2bu,u32(c.memory,esi+0x14u));ecx=u32(c.memory,esi+0xcu);
        c.push(0x388d31u,u32(c.memory,esi+0x10u));eax=u32(c.memory,ecx);
        c.push(0x388d36u,0x388d39u);c.owner(0x388d36u,u32(c.memory,eax+0x24u),8u);
        ecx=scope;c.push(0x388d3cu,0x388d41u);sdk_stop::enter_device_scope(c);
    }
    ecx=scope;c.push(0x388d55u,0x388d5au);sdk_stop::leave_device_scope(c);
    eax=u32(c.memory,0x3911e8u);const auto reference=u32(c.memory,eax);
    compare_flags(c.abi,reference,0xccccccu);esi=c.pop();
    if(reference!=0xccccccu) {
        ecx=ebx;c.push(0x388d6au,0x388d6fu);c.owner(0x388d6au,0x388a8bu,0u);
    }
    edi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi);
}
} // namespace halo2::native_tu15_sound::sdk_stream_lifecycle

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> sdk_stream_lifecycle_kernels() {
    using source_eligibility::run;
    using namespace sdk_stream_lifecycle;
    static constexpr Kernel entries[]{
        {0x388915u,run<sdk_frontend_dpc::drain_frontend_commands>,{0xffu,0u,0xffu},true},
        {0x388978u,run<sdk_frontend_dpc::service_voice_lists>,{0xffu,0u,0xffu},true},
        {0x388b72u,run<sdk_voice_unlink::handle_idle_trap>,{0xffu,0u,0xffu},true},
        {0x388bc2u,run<enqueue_immediate>,{0xffu,0u,0xffu}},
        {0x388ccbu,run<run_immediate_callbacks>,{0xffu,0u,0xffu},true},
        {0x388defu,run<reserve_pause_slots>,{0xffu,0u,0xffu}},
        {0x388e16u,run<release_pause_slots>,{0xffu,0u,0xffu}},
        {0x3890f0u,run<sdk_frontend_dpc::dispatch_pending_events>,{0xffu,0u,0xffu},true},
        {0x389148u,run<cancel_notification>,{0xffu,0u,0xffu},true},
        {0x38918cu,run<sdk_frontend_dpc::dispatch_thunk>,{0xffu,0u,0xffu},true},
        {0x389325u,run<enqueue_notification>,{0xffu,0u,0xffu},true},
        {0x3896cbu,run<stop_drained_stream>,{0xffu,0u,0xffu},true},
        {0x38997cu,run<retire_voice_slots>,{0xffu,0u,0xffu},true},
        {0x3899bcu,run<schedule_voice_notification>,{0xffu,0u,0xffu},true},
        {0x3899ebu,run<cancel_voice_notification>,{0xffu,0u,0xffu},true},
        {0x389cdeu,run<stop_stream>,{0xffu,0u,0xffu},true},
        {0x389dbeu,run<stop_idle_stream>,{0xffu,0u,0xffu},true},
        {0x389eb2u,run<service_voice_notifier>,{0xffu,0u,0xffu},true},
        {0x38a1e2u,run<run_stream_callback>,{0xffu,0u,0xffu},true},
        {0x38af4du,run<choose_voice_list>,{0xffu,0u,0xffu}},
        {0x38afc1u,run<sdk_voice_unlink::unlink_voice>,{0xffu,0u,0xffu},true},
        {0x38b19du,run<sdk_voice_unlink::acknowledge_voice_stop>,{0xffu,0u,0xffu},true},
        {0x38b286u,run<poll_voice_stop>,{0xffu,0u,0xffu},true},
        {0x38b2dau,run<commit_voice_state>,{0xffu,0u,0xffu},true},
        {0x38beeeu,run<wait_for_voice_stop>,{0xffu,0u,0xffu},true},
        {0x38bfd8u,run<stop_voice>,{0xffu,0u,0xffu},true},
        {0x38c3e3u,run<start_voice>,{0xffu,0u,0xffu},true},
        {0x38cad7u,run<service_base_notifier>,{0xffu,0u,0xffu},true},
        {0x38cbb9u,run<schedule_base_notification>,{0xffu,0u,0xffu},true},
        {0x38cbe8u,run<cancel_base_notification>,{0xffu,0u,0xffu},true},
        {0x38eb16u,run<sdk_voice_unlink::fence_voice_processor>,{0xffu,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
