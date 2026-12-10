#pragma once

#include "audio/native_tu15_sound_sdk_buffer_callbacks.hpp"

namespace halo2::native_tu15_sound::sdk_timed_notifications {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using sdk_packet_dma::save_flags;

// Kernel import arguments follow the original 32-bit stack layout.
inline void query_time(Call &c,std::uint32_t push_site,std::uint32_t call_site,std::uint32_t address) {
    c.visit(push_site);c.push(push_site,address);
    c.visit(call_site);const auto target=u32(c.memory,0x41b668u);
    c.push(call_site,call_site+6u);c.owner(call_site,target,4u);
}

struct TimerArmSites {
    std::uint32_t dpc, high, timer_offset, low, timer, call;
};

inline void arm_timer(Call &c,const TimerArmSites &sites,std::uint32_t entry,
                      std::uint32_t dpc,std::uint32_t &apu_register) {
    Flags flags;
    c.visit(sites.dpc);c.push(sites.dpc,dpc);
    c.visit(sites.high);c.push(sites.high,u32(c.memory,entry+0x1cu));
    c.visit(sites.timer_offset);apu_register=flags.plus(apu_register,0x4e8u,4u);save_flags(c,flags);
    c.visit(sites.low);c.push(sites.low,u32(c.memory,entry+0x18u));
    c.visit(sites.timer);c.push(sites.timer,apu_register);
    c.visit(sites.call);const auto target=u32(c.memory,0x41b6f8u);
    c.push(sites.call,sites.call+6u);c.owner(sites.call,target,16u);
}

// 388BE7 cancels a timed record. Only removing the earliest record changes
// the timer, unless the list is now empty and the queued DPC must be removed.
inline void remove_timed_record(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x388be7u);eax=argument(c.memory,c.abi,0u);
    c.visit(0x388bebu);c.push(0x388bebu,ebx);
    c.visit(0x388becu);c.push(0x388becu,esi);
    c.visit(0x388bedu);c.push(0x388bedu,edi);
    c.visit(0x388beeu);edi=ecx;
    c.visit(0x388bf0u);esi=edi+0x4a8u;
    c.visit(0x388bf6u);ebx=0;logic_flags(c.abi,ebx,4u);
    c.visit(0x388bf8u);const auto first=u32(c.memory,esi);compare_flags(c.abi,eax,first);
    c.visit(0x388bfau);c.push(0x388bfau,eax);
    c.visit(0x388bfbu);ebx=unsigned(eax==first);
    c.visit(0x388bfeu);c.push(0x388bfeu,0x388c03u);sdk_packet::unlink_packet(c);
    c.visit(0x388c03u);eax=u32(c.memory,esi);
    c.visit(0x388c05u);compare_flags(c.abi,eax,esi);
    c.visit(0x388c07u);
    if(eax==esi) {
        c.visit(0x388c09u);eax=edi+0x4e8u;
        c.visit(0x388c0fu);c.push(0x388c0fu,eax);
        c.visit(0x388c10u);const auto cancel=u32(c.memory,0x41b788u);
        c.push(0x388c10u,0x388c16u);c.owner(0x388c10u,cancel,4u);
        Flags flags;
        c.visit(0x388c16u);edi=flags.plus(edi,0x510u,4u);save_flags(c,flags);
        c.visit(0x388c1cu);c.push(0x388c1cu,edi);
        c.visit(0x388c1du);const auto dequeue=u32(c.memory,0x41b7f0u);
        c.push(0x388c1du,0x388c23u);c.owner(0x388c1du,dequeue,4u);
        c.visit(0x388c23u);
    } else {
        c.visit(0x388c25u);logic_flags(c.abi,ebx,4u);
        c.visit(0x388c27u);
        if(ebx) {
            c.visit(0x388c29u);ecx=edi+0x510u;
            arm_timer(c,{0x388c2fu,0x388c30u,0x388c33u,0x388c39u,0x388c3cu,0x388c3du},eax,ecx,edi);
        }
    }
    c.visit(0x388c43u);edi=c.pop();
    c.visit(0x388c44u);esi=c.pop();
    c.visit(0x388c45u);ebx=c.pop();
    c.visit(0x388c46u);pop_return(c.memory,c.abi,4u);
}

// Compare FILETIME's signed high word and, on a tie, its unsigned low word.
// The two short-circuit branches have separate original instruction sites.
inline bool queued_deadline_after(Call &c,std::uint32_t record,std::uint32_t &work,
                                  std::uint32_t low,std::uint32_t high) {
    c.visit(0x38927au);work=u32(c.memory,record+0x1cu);
    c.visit(0x38927du);compare_flags(c.abi,work,high);
    const auto signed_work=std::bit_cast<std::int32_t>(work);
    const auto signed_high=std::bit_cast<std::int32_t>(high);
    c.visit(0x38927fu);
    if(signed_work>signed_high)return true;
    c.visit(0x389281u);
    if(signed_work<signed_high)return false;
    c.visit(0x389283u);work=u32(c.memory,record+0x18u);
    c.visit(0x389286u);compare_flags(c.abi,work,low);
    c.visit(0x389288u);
    return work>low;
}

// 3891FA accepts absolute deadlines and negative relative intervals. It
// inserts after equal deadlines and arms the native timer only for a new head.
inline void insert_timed_record(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x3891fau);c.push(0x3891fau,ebp);
    c.visit(0x3891fbu);ebp=esp;
    c.visit(0x3891fdu);esp=flags.minus(esp,12u,4u);save_flags(c,flags);
    c.visit(0x389200u);c.push(0x389200u,esi);
    c.visit(0x389201u);esi=u32(c.memory,ebp+8u);
    c.visit(0x389204u);eax=u32(c.memory,esi+0x18u);
    c.visit(0x389207u);eax|=u32(c.memory,esi+0x1cu);logic_flags(c.abi,eax,4u);
    c.visit(0x38920au);c.push(0x38920au,edi);
    c.visit(0x38920bu);edi=ecx;
    c.visit(0x38920du);store(c.memory,c.observe,0x38920du,ebp-4u,edi);
    c.visit(0x389210u);bool accepted=eax!=0u;
    if(accepted) {
        c.visit(0x389216u);eax=ebp-12u;
        query_time(c,0x389219u,0x38921au,eax);
        c.visit(0x389220u);eax=u32(c.memory,esi+0x1cu);
        c.visit(0x389223u);logic_flags(c.abi,eax,4u);
        c.visit(0x389225u);ecx=u32(c.memory,esi+0x18u);
        c.visit(0x389228u);
        if(std::bit_cast<std::int32_t>(eax)<=0) {
            c.visit(0x38922au);bool relative=std::bit_cast<std::int32_t>(eax)<0;
            if(!relative) {
                c.visit(0x38922cu);logic_flags(c.abi,ecx,4u);
                c.visit(0x38922eu);relative=ecx==0u;
            }
            if(relative) {
                c.visit(0x389230u);edx=u32(c.memory,ebp-12u);
                c.visit(0x389233u);edx=flags.minus(edx,ecx,4u);save_flags(c,flags);
                c.visit(0x389235u);ecx=u32(c.memory,ebp-8u);
                c.visit(0x389238u);ecx=flags.borrow(ecx,eax,4u);save_flags(c,flags);
                c.visit(0x38923au);store(c.memory,c.observe,0x38923au,esi+0x18u,edx);
                c.visit(0x38923du);store(c.memory,c.observe,0x38923du,esi+0x1cu,ecx);
            }
        }
        c.visit(0x389240u);eax=u32(c.memory,esi+0x1cu);
        c.visit(0x389243u);const auto now_high=u32(c.memory,ebp-8u);compare_flags(c.abi,eax,now_high);
        c.visit(0x389246u);accepted=std::bit_cast<std::int32_t>(eax)>=std::bit_cast<std::int32_t>(now_high);
        if(accepted) {
            c.visit(0x389248u);
            if(eax==now_high) {
                c.visit(0x38924au);eax=u32(c.memory,esi+0x18u);
                c.visit(0x38924du);const auto now_low=u32(c.memory,ebp-12u);compare_flags(c.abi,eax,now_low);
                c.visit(0x389250u);accepted=eax>now_low;
            }
        }
    }
    if(accepted) {
        c.visit(0x389252u);const auto queued=u8(c.memory,esi+8u)&2u;logic_flags(c.abi,queued);
        c.visit(0x389256u);store(c.memory,c.observe,0x389256u,ebp+8u,1u);
        c.visit(0x38925du);
        if(queued) {
            c.visit(0x38925fu);c.push(0x38925fu,esi);
            c.visit(0x389260u);ecx=edi;
            c.visit(0x389262u);c.push(0x389262u,0x389267u);sdk_stream_lifecycle::cancel_notification(c);
        }
        c.visit(0x389267u);ecx=edi+0x4a8u;
        c.visit(0x38926du);eax=u32(c.memory,ecx);
        c.visit(0x38926fu);compare_flags(c.abi,eax,ecx);
        c.visit(0x389271u);
        if(eax!=ecx) {
            c.visit(0x389273u);edx=u32(c.memory,esi+0x18u);
            c.visit(0x389276u);edi=u32(c.memory,esi+0x1cu);
            c.visit(0x389279u);c.push(0x389279u,ebx);
            while(!queued_deadline_after(c,eax,ebx,edx,edi)) {
                c.visit(0x38928au);eax=u32(c.memory,eax);
                c.visit(0x38928cu);compare_flags(c.abi,eax,ecx);
                c.visit(0x38928eu);
                if(eax==ecx)break;
            }
            c.visit(0x389290u);edi=u32(c.memory,ebp-4u);
            c.visit(0x389293u);ebx=c.pop();
        }
        c.visit(0x389294u);store(c.memory,c.observe,0x389294u,esi,eax);
        c.visit(0x389296u);eax=u32(c.memory,eax+4u);
        c.visit(0x389299u);store(c.memory,c.observe,0x389299u,esi+4u,eax);
        c.visit(0x38929cu);store(c.memory,c.observe,0x38929cu,eax,esi);
        c.visit(0x38929eu);eax=u32(c.memory,esi);
        c.visit(0x3892a0u);store(c.memory,c.observe,0x3892a0u,eax+4u,esi);
        c.visit(0x3892a3u);const auto first=u32(c.memory,ecx);compare_flags(c.abi,esi,first);
        c.visit(0x3892a5u);
        if(esi==first) {
            c.visit(0x3892a7u);eax=edi+0x510u;
            arm_timer(c,{0x3892adu,0x3892aeu,0x3892b1u,0x3892b7u,0x3892bau,0x3892bbu},esi,eax,edi);
            c.visit(0x3892c1u);
        }
    } else {
        c.visit(0x3892c3u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x3892c3u,ebp+8u,0u);
    }
    c.visit(0x3892c7u);eax=u32(c.memory,ebp+8u);
    c.visit(0x3892cau);edi=c.pop();
    c.visit(0x3892cbu);esi=c.pop();
    c.visit(0x3892ccu);esp=ebp;ebp=c.pop();
    c.visit(0x3892cdu);pop_return(c.memory,c.abi,4u);
}

// 388C49 drains due records while holding the same worker scope as the
// original DPC. The callback can change the list, so fetch the head anew.
inline void consume_due_records(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x388c49u);c.push(0x388c49u,ebp);
    c.visit(0x388c4au);ebp=esp;
    c.visit(0x388c4cu);esp=flags.minus(esp,0x10u,4u);save_flags(c,flags);
    c.visit(0x388c4fu);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x388c4fu,ebp-12u,0u);
    c.visit(0x388c53u);c.push(0x388c53u,ebx);
    c.visit(0x388c54u);c.push(0x388c54u,esi);
    c.visit(0x388c55u);ebx=ecx;
    c.visit(0x388c57u);c.push(0x388c57u,edi);
    c.visit(0x388c58u);ecx=ebp-16u;
    c.visit(0x388c5bu);c.push(0x388c5bu,0x388c60u);sdk_stop::enter_device_scope(c);
    c.visit(0x388c60u);edi=ebx+0x4a8u;
    c.visit(0x388c66u);
    for(;;) {
        c.visit(0x388c9cu);esi=u32(c.memory,edi);
        c.visit(0x388c9eu);compare_flags(c.abi,esi,edi);
        c.visit(0x388ca0u);
        if(esi==edi) {c.visit(0x388ca2u);break;}
        c.visit(0x388c68u);eax=ebp-8u;
        query_time(c,0x388c6bu,0x388c6cu,eax);
        c.visit(0x388c72u);eax=u32(c.memory,esi+0x1cu);
        c.visit(0x388c75u);const auto now_high=u32(c.memory,ebp-4u);compare_flags(c.abi,eax,now_high);
        c.visit(0x388c78u);bool future=std::bit_cast<std::int32_t>(eax)>std::bit_cast<std::int32_t>(now_high);
        if(!future) {
            c.visit(0x388c7au);
            if(eax==now_high) {
                c.visit(0x388c7cu);eax=u32(c.memory,esi+0x18u);
                c.visit(0x388c7fu);const auto now_low=u32(c.memory,ebp-8u);compare_flags(c.abi,eax,now_low);
                c.visit(0x388c82u);future=eax>now_low;
            }
        }
        if(future) {
            c.visit(0x388ca4u);eax=ebx+0x510u;
            arm_timer(c,{0x388caau,0x388cabu,0x388caeu,0x388cb4u,0x388cb7u,0x388cb8u},esi,eax,ebx);
            break;
        }
        c.visit(0x388c84u);const auto status=u32(c.memory,esi+8u)&~2u;
        logic_flags(c.abi,status,4u);store(c.memory,c.observe,0x388c84u,esi+8u,status);
        c.visit(0x388c88u);c.push(0x388c88u,esi);
        c.visit(0x388c89u);c.push(0x388c89u,0x388c8eu);sdk_packet::unlink_packet(c);
        c.visit(0x388c8eu);c.push(0x388c8eu,u32(c.memory,esi+0x14u));
        c.visit(0x388c91u);ecx=u32(c.memory,esi+0xcu);
        c.visit(0x388c94u);c.push(0x388c94u,u32(c.memory,esi+0x10u));
        c.visit(0x388c97u);eax=u32(c.memory,ecx);
        c.visit(0x388c99u);const auto target=u32(c.memory,eax+0x24u);
        c.push(0x388c99u,0x388c9cu);c.owner(0x388c99u,target,8u);
    }
    c.visit(0x388cbeu);ecx=ebp-16u;
    c.visit(0x388cc1u);c.push(0x388cc1u,0x388cc6u);sdk_stop::leave_device_scope(c);
    c.visit(0x388cc6u);edi=c.pop();
    c.visit(0x388cc7u);esi=c.pop();
    c.visit(0x388cc8u);ebx=c.pop();
    c.visit(0x388cc9u);esp=ebp;ebp=c.pop();
    c.visit(0x388ccau);pop_return(c.memory,c.abi);
}

inline void dispatch_dpc(Call &c) {
    c.visit(0x38901du);c.abi.gp[1]=argument(c.memory,c.abi,1u);
    c.visit(0x389021u);c.push(0x389021u,0x389026u);consume_due_records(c);
    c.visit(0x389026u);pop_return(c.memory,c.abi,16u);
}

// 38D1DD, restricted to the authenticated index-4 timed route. The other
// selector arms do not enter through this retained timed record.
inline void dispatch_inactive_timed_voice(Call &c) {
    auto &eax=c.abi.gp[0];
    Flags flags;
    c.visit(0x38d1ddu);eax=argument(c.memory,c.abi,0u);
    if(eax!=4u)throw FormatError("Timed source callback lost its retained index-4 argument");
    c.visit(0x38d1e1u);eax=flags.minus(eax,0u,4u);save_flags(c,flags);
    c.visit(0x38d1e4u);
    for(const auto site:{0x38d1e6u,0x38d1e9u,0x38d1ecu,0x38d1efu}) {
        c.visit(site);eax=flags.increment(eax,4u,true);save_flags(c,flags);
        c.visit(site+1u);
    }
    c.visit(0x38d200u);c.push(0x38d200u,argument(c.memory,c.abi,1u));
    c.visit(0x38d204u);c.push(0x38d204u,0x38d209u);sdk_buffer_callbacks::complete_timed_buffer<false>(c);
    c.visit(0x38d209u);
    c.visit(0x38d229u);pop_return(c.memory,c.abi,8u);
}
}
