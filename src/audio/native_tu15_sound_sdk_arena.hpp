#pragma once

#include "audio/native_tu15_sound_sdk_buffer_dma.hpp"

namespace halo2::native_tu15_sound::sdk_arena {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using sdk_packet_dma::save_flags;

inline void retain_reference(Call &c) {
    auto &eax=c.abi.gp[0];
    Flags flags;flags.load(c.abi.eflags);
    c.visit(0x383decu);eax=argument(c.memory,c.abi,0u);
    c.visit(0x383df0u);const auto count=flags.increment(u32(c.memory,eax+4u),4u,false);save_flags(c,flags);
    store(c.memory,c.observe,0x383df0u,eax+4u,count);
    c.visit(0x383df3u);eax=u32(c.memory,eax+4u);
    c.visit(0x383df6u);pop_return(c.memory,c.abi,4u);
}

inline void release_reference(Call &c) {
    auto &eax=c.abi.gp[0], &ecx=c.abi.gp[1];
    Flags flags;
    c.visit(0x383e0au);ecx=argument(c.memory,c.abi,0u);
    c.visit(0x383e0eu);eax=u32(c.memory,ecx+4u);
    c.visit(0x383e11u);logic_flags(c.abi,eax,4u);
    c.visit(0x383e13u);
    bool destroy=false;
    if(eax) {
        c.visit(0x383e15u);flags.load(c.abi.eflags);eax=flags.increment(eax,4u,true);save_flags(c,flags);
        c.visit(0x383e16u);store(c.memory,c.observe,0x383e16u,ecx+4u,eax);
        c.visit(0x383e19u);destroy=eax==0u;
    }
    if(destroy) {
        c.visit(0x383e1bu);eax=u32(c.memory,ecx);
        c.visit(0x383e1du);c.push(0x383e1du,ecx);
        c.visit(0x383e1eu);c.push(0x383e1eu,0x383e21u);c.owner(0x383e1eu,u32(c.memory,eax+0xcu),4u);
        c.visit(0x383e21u);eax=0u;logic_flags(c.abi,eax,4u);
        c.visit(0x383e23u);
    } else {
        c.visit(0x383e25u);eax=u32(c.memory,ecx+4u);
    }
    c.visit(0x383e28u);pop_return(c.memory,c.abi,4u);
}

inline void insert_run(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38a313u);eax=argument(c.memory,c.abi,0u);
    c.visit(0x38a317u);ecx=argument(c.memory,c.abi,2u);
    c.visit(0x38a31bu);edx=u32(c.memory,ecx);
    c.visit(0x38a31du);store(c.memory,c.observe,0x38a31du,eax+4u,ecx);
    c.visit(0x38a320u);ecx=edx;
    c.visit(0x38a322u);store(c.memory,c.observe,0x38a322u,eax,edx);
    c.visit(0x38a324u);store(c.memory,c.observe,0x38a324u,ecx+4u,eax);
    c.visit(0x38a327u);ecx=u32(c.memory,eax+4u);
    c.visit(0x38a32au);store(c.memory,c.observe,0x38a32au,ecx,eax);
    c.visit(0x38a32cu);ecx=argument(c.memory,c.abi,1u);
    c.visit(0x38a330u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a330u,eax+0xcu,0u);
    c.visit(0x38a334u);store(c.memory,c.observe,0x38a334u,eax+8u,ecx);
    c.visit(0x38a337u);pop_return(c.memory,c.abi,12u);
}

inline void merge_runs(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a768u);eax=argument(c.memory,c.abi,1u);
    c.visit(0x38a76cu);ecx=u32(c.memory,eax+8u);
    c.visit(0x38a76fu);c.push(0x38a76fu,esi);
    c.visit(0x38a770u);esi=u32(c.memory,esp+8u);
    c.visit(0x38a774u);const auto length=flags.plus(u32(c.memory,esi+8u),ecx,4u);save_flags(c,flags);
    store(c.memory,c.observe,0x38a774u,esi+8u,length);
    c.visit(0x38a777u);c.push(0x38a777u,eax);
    c.visit(0x38a778u);c.push(0x38a778u,0x38a77du);sdk_packet::unlink_packet(c);
    c.visit(0x38a77du);eax=esi;
    c.visit(0x38a77fu);esi=c.pop();
    c.visit(0x38a780u);pop_return(c.memory,c.abi,8u);
}

// The arena best-fits among free ranges and only splits off a remainder
// larger than 0x50 bytes. Its cached largest free range is recomputed on use.
inline void allocate(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a687u);c.push(0x38a687u,ebp);
    c.visit(0x38a688u);ebp=esp;
    c.visit(0x38a68au);c.push(0x38a68au,ecx);
    c.visit(0x38a68bu);c.push(0x38a68bu,ecx);
    c.visit(0x38a68cu);c.push(0x38a68cu,ebx);
    c.visit(0x38a68du);c.push(0x38a68du,esi);
    c.visit(0x38a68eu);c.push(0x38a68eu,edi);
    c.visit(0x38a68fu);edi=ecx;
    c.visit(0x38a691u);ebx=0u;logic_flags(c.abi,ebx,4u);
    c.visit(0x38a693u);ecx=ebp-8u;
    c.visit(0x38a696u);store(c.memory,c.observe,0x38a696u,ebp-4u,ebx);
    c.visit(0x38a699u);c.push(0x38a699u,0x38a69eu);sdk_stop::enter_device_scope(c);
    c.visit(0x38a69eu);esi=u32(c.memory,ebp+8u);
    c.visit(0x38a6a1u);eax=u32(c.memory,edi+0x18u);
    c.visit(0x38a6a4u);esi=flags.plus(esi,0x17u,4u);save_flags(c,flags);
    c.visit(0x38a6a7u);esi=flags.right(esi,3u,4u,false);save_flags(c,flags);
    c.visit(0x38a6aau);esi=flags.shift(esi,3u,4u);save_flags(c,flags);
    c.visit(0x38a6adu);logic_flags(c.abi,eax,4u);
    c.visit(0x38a6afu);
    if(eax) {
        c.visit(0x38a6b5u);const auto largest=u32(c.memory,eax+8u);compare_flags(c.abi,largest,esi);
        c.visit(0x38a6b8u);
        if(largest>=esi) {
            c.visit(0x38a6beu);edx=edi+0x10u;
            c.visit(0x38a6c1u);eax=u32(c.memory,edx);
            c.visit(0x38a6c3u);compare_flags(c.abi,eax,edx);
            c.visit(0x38a6c5u);
            if(eax!=edx) {
                do {
                    c.visit(0x38a6cbu);const auto tag=u32(c.memory,eax+0xcu);compare_flags(c.abi,tag,0u);
                    c.visit(0x38a6cfu);
                    if(!tag) {
                        c.visit(0x38a6d1u);ecx=u32(c.memory,eax+8u);
                        c.visit(0x38a6d4u);compare_flags(c.abi,ecx,esi);
                        c.visit(0x38a6d6u);
                        if(ecx>=esi) {
                            c.visit(0x38a6d8u);logic_flags(c.abi,ebx,4u);
                            c.visit(0x38a6dau);bool use=!ebx;
                            if(ebx) {
                                c.visit(0x38a6dcu);const auto prior=u32(c.memory,ebx+8u);compare_flags(c.abi,ecx,prior);
                                c.visit(0x38a6dfu);use=ecx<prior;
                            }
                            if(use) {c.visit(0x38a6e1u);ebx=eax;}
                        }
                    }
                    c.visit(0x38a6e3u);eax=u32(c.memory,eax);
                    c.visit(0x38a6e5u);compare_flags(c.abi,eax,edx);
                    c.visit(0x38a6e7u);
                } while(eax!=edx);
                c.visit(0x38a6e9u);logic_flags(c.abi,ebx,4u);
                c.visit(0x38a6ebu);
            }
        }
    }
    if(ebx) {
        c.visit(0x38a6edu);eax=u32(c.memory,ebx+8u);
        c.visit(0x38a6f0u);ecx=esi+0x50u;
        c.visit(0x38a6f3u);compare_flags(c.abi,ecx,eax);
        c.visit(0x38a6f5u);
        if(ecx<eax) {
            c.visit(0x38a6f7u);c.push(0x38a6f7u,ebx);
            c.visit(0x38a6f8u);eax=flags.minus(eax,esi,4u);save_flags(c,flags);
            c.visit(0x38a6fau);c.push(0x38a6fau,eax);
            c.visit(0x38a6fbu);eax=ebx+esi;
            c.visit(0x38a6feu);c.push(0x38a6feu,eax);
            c.visit(0x38a6ffu);ecx=edi;
            c.visit(0x38a701u);c.push(0x38a701u,0x38a706u);insert_run(c);
            c.visit(0x38a706u);store(c.memory,c.observe,0x38a706u,ebx+8u,esi);
        }
        c.visit(0x38a709u);store(c.memory,c.observe,0x38a709u,ebx+0xcu,0x706f6c73u);
        c.visit(0x38a710u);const auto cached=u32(c.memory,edi+0x18u);compare_flags(c.abi,ebx,cached);
        c.visit(0x38a713u);
        if(ebx==cached) {
            c.visit(0x38a715u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a715u,edi+0x18u,0u);
            c.visit(0x38a719u);ecx=edi+0x10u;
            c.visit(0x38a71cu);eax=u32(c.memory,ecx);
            c.visit(0x38a71eu);
            for(;;) {
                c.visit(0x38a73au);compare_flags(c.abi,eax,ecx);
                c.visit(0x38a73cu);if(eax==ecx)break;
                c.visit(0x38a720u);const auto tag=u32(c.memory,eax+0xcu);compare_flags(c.abi,tag,0u);
                c.visit(0x38a724u);
                if(!tag) {
                    c.visit(0x38a726u);edx=u32(c.memory,edi+0x18u);
                    c.visit(0x38a729u);logic_flags(c.abi,edx,4u);
                    c.visit(0x38a72bu);bool use=!edx;
                    if(edx) {
                        c.visit(0x38a72du);esi=u32(c.memory,eax+8u);
                        c.visit(0x38a730u);const auto prior=u32(c.memory,edx+8u);compare_flags(c.abi,esi,prior);
                        c.visit(0x38a733u);use=esi>prior;
                    }
                    if(use) {c.visit(0x38a735u);store(c.memory,c.observe,0x38a735u,edi+0x18u,eax);}
                }
                c.visit(0x38a738u);eax=u32(c.memory,eax);
            }
        }
        c.visit(0x38a73eu);eax=u32(c.memory,0x39134cu);
        c.visit(0x38a743u);ecx=u32(c.memory,ebx+8u);
        c.visit(0x38a746u);const auto used=flags.plus(u32(c.memory,eax),ecx,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x38a746u,eax,used);
        c.visit(0x38a748u);eax=u32(c.memory,edi);
        c.visit(0x38a74au);c.push(0x38a74au,edi);
        c.visit(0x38a74bu);const auto target=u32(c.memory,eax+4u);c.push(0x38a74bu,0x38a74eu);
        if(target==0x383decu)retain_reference(c);
        else c.owner(0x38a74bu,target,4u);
    }
    c.visit(0x38a74eu);ecx=ebp-8u;
    c.visit(0x38a751u);c.push(0x38a751u,0x38a756u);sdk_stop::leave_device_scope(c);
    c.visit(0x38a756u);eax=ebx;
    c.visit(0x38a758u);ebx=flags.plus(ebx,0x10u,4u);save_flags(c,flags);
    c.visit(0x38a75bu);eax=flags.minus(0u,eax,4u);save_flags(c,flags);
    c.visit(0x38a75du);edi=c.pop();
    c.visit(0x38a75eu);eax=flags.borrow(eax,eax,4u);save_flags(c,flags);
    c.visit(0x38a760u);esi=c.pop();
    c.visit(0x38a761u);eax&=ebx;logic_flags(c.abi,eax,4u);
    c.visit(0x38a763u);ebx=c.pop();
    c.visit(0x38a764u);esp=ebp;ebp=c.pop();
    c.visit(0x38a765u);pop_return(c.memory,c.abi,4u);
}

inline void release(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a8a4u);c.push(0x38a8a4u,ebp);
    c.visit(0x38a8a5u);ebp=esp;
    c.visit(0x38a8a7u);c.push(0x38a8a7u,ecx);
    c.visit(0x38a8a8u);c.push(0x38a8a8u,ecx);
    c.visit(0x38a8a9u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a8a9u,ebp-4u,0u);
    c.visit(0x38a8adu);c.push(0x38a8adu,ebx);
    c.visit(0x38a8aeu);c.push(0x38a8aeu,esi);
    c.visit(0x38a8afu);esi=u32(c.memory,ebp+8u);
    c.visit(0x38a8b2u);c.push(0x38a8b2u,edi);
    c.visit(0x38a8b3u);edi=ecx;
    c.visit(0x38a8b5u);ecx=ebp-8u;
    c.visit(0x38a8b8u);esi=flags.plus(esi,0xfffffff0u,4u);save_flags(c,flags);
    c.visit(0x38a8bbu);c.push(0x38a8bbu,0x38a8c0u);sdk_stop::enter_device_scope(c);
    c.visit(0x38a8c0u);eax=u32(c.memory,0x39134cu);
    c.visit(0x38a8c5u);ecx=u32(c.memory,esi+8u);
    c.visit(0x38a8c8u);const auto used=flags.minus(u32(c.memory,eax),ecx,4u);save_flags(c,flags);
    store(c.memory,c.observe,0x38a8c8u,eax,used);
    c.visit(0x38a8cau);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a8cau,esi+0xcu,0u);
    c.visit(0x38a8ceu);ebx=edi+0x10u;
    c.visit(0x38a8d1u);
    for(;;) {
        c.visit(0x38a8edu);eax=u32(c.memory,esi);
        c.visit(0x38a8efu);compare_flags(c.abi,eax,ebx);
        c.visit(0x38a8f1u);
        if(eax==ebx) {c.visit(0x38a8f3u);break;}
        c.visit(0x38a8d3u);const auto tag=u32(c.memory,eax+0xcu);compare_flags(c.abi,tag,0u);
        c.visit(0x38a8d7u);if(tag)break;
        c.visit(0x38a8d9u);ecx=u32(c.memory,esi+8u);
        c.visit(0x38a8dcu);ecx=flags.plus(ecx,esi,4u);save_flags(c,flags);
        c.visit(0x38a8deu);compare_flags(c.abi,ecx,eax);
        c.visit(0x38a8e0u);if(ecx!=eax)break;
        c.visit(0x38a8e2u);c.push(0x38a8e2u,eax);
        c.visit(0x38a8e3u);c.push(0x38a8e3u,esi);
        c.visit(0x38a8e4u);ecx=edi;
        c.visit(0x38a8e6u);c.push(0x38a8e6u,0x38a8ebu);merge_runs(c);
        c.visit(0x38a8ebu);esi=eax;
    }
    for(;;) {
        c.visit(0x38a90fu);eax=u32(c.memory,esi+4u);
        c.visit(0x38a912u);compare_flags(c.abi,eax,ebx);
        c.visit(0x38a914u);if(eax==ebx)break;
        c.visit(0x38a8f5u);const auto tag=u32(c.memory,eax+0xcu);compare_flags(c.abi,tag,0u);
        c.visit(0x38a8f9u);if(tag)break;
        c.visit(0x38a8fbu);ecx=u32(c.memory,eax+8u);
        c.visit(0x38a8feu);ecx=flags.plus(ecx,eax,4u);save_flags(c,flags);
        c.visit(0x38a900u);compare_flags(c.abi,ecx,esi);
        c.visit(0x38a902u);if(ecx!=esi)break;
        c.visit(0x38a904u);c.push(0x38a904u,esi);
        c.visit(0x38a905u);c.push(0x38a905u,eax);
        c.visit(0x38a906u);ecx=edi;
        c.visit(0x38a908u);c.push(0x38a908u,0x38a90du);merge_runs(c);
        c.visit(0x38a90du);esi=eax;
    }
    c.visit(0x38a916u);eax=u32(c.memory,edi+0x18u);
    c.visit(0x38a919u);logic_flags(c.abi,eax,4u);
    c.visit(0x38a91bu);bool use=!eax;
    if(eax) {
        c.visit(0x38a91du);ecx=u32(c.memory,esi+8u);
        c.visit(0x38a920u);const auto prior=u32(c.memory,eax+8u);compare_flags(c.abi,ecx,prior);
        c.visit(0x38a923u);use=ecx>prior;
    }
    if(use) {c.visit(0x38a925u);store(c.memory,c.observe,0x38a925u,edi+0x18u,esi);}
    c.visit(0x38a928u);eax=u32(c.memory,edi);
    c.visit(0x38a92au);c.push(0x38a92au,edi);
    c.visit(0x38a92bu);const auto target=u32(c.memory,eax+8u);c.push(0x38a92bu,0x38a92eu);
    if(target==0x383e0au)release_reference(c);
    else c.owner(0x38a92bu,target,4u);
    c.visit(0x38a92eu);ecx=ebp-8u;
    c.visit(0x38a931u);c.push(0x38a931u,0x38a936u);sdk_stop::leave_device_scope(c);
    c.visit(0x38a936u);edi=c.pop();
    c.visit(0x38a937u);esi=c.pop();
    c.visit(0x38a938u);ebx=c.pop();
    c.visit(0x38a939u);esp=ebp;ebp=c.pop();
    c.visit(0x38a93au);pop_return(c.memory,c.abi,4u);
}
}
