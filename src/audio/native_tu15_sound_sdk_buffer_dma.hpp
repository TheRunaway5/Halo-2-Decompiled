#pragma once

#include "audio/native_tu15_sound_sdk_packet.hpp"
#include "audio/native_tu15_sound_sdk_packet_dma.hpp"
#include "halo2/source_sound_pio_storage_tu15.hpp"

namespace halo2::native_tu15_sound::sdk_buffer_dma {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using sdk_packet_dma::save_flags;

// 38A2DD inserts the remainder of a split run immediately after its prefix.
inline void split_mapping_row(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38a2ddu);eax=argument(c.memory,c.abi,0u);
    c.visit(0x38a2e1u);ecx=argument(c.memory,c.abi,3u);
    c.visit(0x38a2e5u);edx=u32(c.memory,ecx);
    c.visit(0x38a2e7u);store(c.memory,c.observe,0x38a2e7u,eax+4u,ecx);
    c.visit(0x38a2eau);ecx=edx;
    c.visit(0x38a2ecu);store(c.memory,c.observe,0x38a2ecu,eax,edx);
    c.visit(0x38a2eeu);store(c.memory,c.observe,0x38a2eeu,ecx+4u,eax);
    c.visit(0x38a2f1u);ecx=u32(c.memory,eax+4u);
    c.visit(0x38a2f4u);store(c.memory,c.observe,0x38a2f4u,ecx,eax);
    c.visit(0x38a2f6u);low16(ecx,u16(c.memory,esp+8u));
    c.visit(0x38a2fbu);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a2fbu,eax+0xcu,0u);
    c.visit(0x38a2ffu);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a2ffu,eax+0x10u,0u);
    c.visit(0x38a303u);store16(c.memory,c.observe,0x38a303u,eax+8u,ecx);
    c.visit(0x38a307u);low16(ecx,u16(c.memory,esp+0xcu));
    c.visit(0x38a30cu);store16(c.memory,c.observe,0x38a30cu,eax+0xau,ecx);
    c.visit(0x38a310u);pop_return(c.memory,c.abi,16u);
}

inline void construct_mapping_pool(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38a33au);eax=ecx;
    c.visit(0x38a33cu);ecx=eax+4u;
    c.visit(0x38a33fu);store(c.memory,c.observe,0x38a33fu,eax+8u,ecx);
    c.visit(0x38a342u);store(c.memory,c.observe,0x38a342u,ecx,ecx);
    c.visit(0x38a344u);ecx=eax+0xcu;
    c.visit(0x38a347u);store(c.memory,c.observe,0x38a347u,eax,0x4212f0u);
    c.visit(0x38a34du);store(c.memory,c.observe,0x38a34du,eax+0x1cu,0x390bd8u);
    c.visit(0x38a354u);store(c.memory,c.observe,0x38a354u,eax+0x10u,ecx);
    c.visit(0x38a357u);store(c.memory,c.observe,0x38a357u,ecx,ecx);
    c.visit(0x38a359u);pop_return(c.memory,c.abi);
}

inline void destroy_mapping_pool(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38a35au);c.push(0x38a35au,esi);
    c.visit(0x38a35bu);esi=ecx;
    c.visit(0x38a35du);eax=u32(c.memory,esi+0x14u);
    c.visit(0x38a360u);logic_flags(c.abi,eax,4u);
    c.visit(0x38a362u);store(c.memory,c.observe,0x38a362u,esi,0x4212f0u);
    c.visit(0x38a368u);
    if(eax) {
        c.visit(0x38a36au);c.push(0x38a36au,eax);
        c.visit(0x38a36bu);c.push(0x38a36bu,0x38a370u);c.owner(0x38a36bu,0x387a9au,4u);
        c.visit(0x38a370u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a370u,esi+0x14u,0u);
    }
    c.visit(0x38a374u);eax=u32(c.memory,esi+0x1cu);
    c.visit(0x38a377u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a377u,eax,0u);
    c.visit(0x38a37au);esi=c.pop();
    c.visit(0x38a37bu);pop_return(c.memory,c.abi);
}

// The first pool record covers every usable slot. The remaining records
// form a spare list used when reserving a prefix of a free run.
inline void initialize_mapping_pool(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a37cu);c.push(0x38a37cu,ebp);
    c.visit(0x38a37du);ebp=esp;
    c.visit(0x38a37fu);c.push(0x38a37fu,ebx);
    c.visit(0x38a380u);c.push(0x38a380u,esi);
    c.visit(0x38a381u);c.push(0x38a381u,edi);
    c.visit(0x38a382u);edi=u16(c.memory,ebp+8u);
    c.visit(0x38a386u);esi=ecx;
    c.visit(0x38a388u);eax=u32(c.memory,esi+0x1cu);
    c.visit(0x38a38bu);store(c.memory,c.observe,0x38a38bu,eax,edi);
    c.visit(0x38a38du);c.push(0x38a38du,1u);
    c.visit(0x38a38fu);eax=edi+edi*4u+5u;
    c.visit(0x38a393u);flags.load(c.abi.eflags);eax=flags.shift(eax,2u,4u);save_flags(c,flags);
    c.visit(0x38a396u);c.push(0x38a396u,eax);
    c.visit(0x38a397u);c.push(0x38a397u,0x61645344u);
    c.visit(0x38a39cu);c.push(0x38a39cu,0x38a3a1u);c.owner(0x38a39cu,0x387a32u,12u);
    c.visit(0x38a3a1u);ebx=eax;
    c.visit(0x38a3a3u);ebx=flags.minus(0u,ebx,4u);save_flags(c,flags);
    c.visit(0x38a3a5u);ebx=flags.borrow(ebx,ebx,4u);save_flags(c,flags);
    c.visit(0x38a3a7u);ebx=flags.logic(ebx&0x7ff8fff2u,4u);save_flags(c,flags);
    c.visit(0x38a3adu);ebx=flags.plus(ebx,0x8007000eu,4u);save_flags(c,flags);
    c.visit(0x38a3b3u);store(c.memory,c.observe,0x38a3b3u,esi+0x14u,eax);
    c.visit(0x38a3b6u);
    if(!flags.sf) {
        c.visit(0x38a3b8u);ecx=esi+4u;
        c.visit(0x38a3bbu);c.push(0x38a3bbu,ecx);
        c.visit(0x38a3bcu);c.push(0x38a3bcu,u32(c.memory,ebp+8u));
        c.visit(0x38a3bfu);ecx=esi;
        c.visit(0x38a3c1u);c.push(0x38a3c1u,0u);
        c.visit(0x38a3c3u);c.push(0x38a3c3u,eax);
        c.visit(0x38a3c4u);c.push(0x38a3c4u,0x38a3c9u);split_mapping_row(c);
        c.visit(0x38a3c9u);store(c.memory,c.observe,0x38a3c9u,esi+0x18u,eax);
        c.visit(0x38a3ccu);eax=edi+1u;
        c.visit(0x38a3cfu);compare_flags(c.abi,eax,1u);
        c.visit(0x38a3d2u);
        if(eax>1u) {
            c.visit(0x38a3d4u);ecx=esi+0xcu;
            c.visit(0x38a3d7u);store(c.memory,c.observe,0x38a3d7u,ebp+8u,0x14u);
            c.visit(0x38a3deu);edx=eax-1u;
            do {
                c.visit(0x38a3e1u);eax=u32(c.memory,esi+0x14u);
                c.visit(0x38a3e4u);eax=flags.plus(eax,u32(c.memory,ebp+8u),4u);save_flags(c,flags);
                c.visit(0x38a3e7u);
                const auto next=flags.plus(u32(c.memory,ebp+8u),0x14u,4u);save_flags(c,flags);
                store(c.memory,c.observe,0x38a3e7u,ebp+8u,next);
                c.visit(0x38a3ebu);edx=flags.increment(edx,4u,true);save_flags(c,flags);
                c.visit(0x38a3ecu);store(c.memory,c.observe,0x38a3ecu,eax,ecx);
                c.visit(0x38a3eeu);edi=u32(c.memory,ecx+4u);
                c.visit(0x38a3f1u);store(c.memory,c.observe,0x38a3f1u,eax+4u,edi);
                c.visit(0x38a3f4u);store(c.memory,c.observe,0x38a3f4u,ecx+4u,eax);
                c.visit(0x38a3f7u);edi=u32(c.memory,eax+4u);
                c.visit(0x38a3fau);store(c.memory,c.observe,0x38a3fau,edi,eax);
                c.visit(0x38a3fcu);
            } while(edx);
        }
    }
    c.visit(0x38a3feu);edi=c.pop();
    c.visit(0x38a3ffu);esi=c.pop();
    c.visit(0x38a400u);eax=ebx;
    c.visit(0x38a402u);ebx=c.pop();
    c.visit(0x38a403u);ebp=c.pop();
    c.visit(0x38a404u);pop_return(c.memory,c.abi,4u);
}

// 38A407 selects the smallest available run that fits. Equal-sized runs
// retain source list order. A partial fit uses the head of the spare list.
inline void reserve_mapping_slots(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a407u);c.push(0x38a407u,esi);
    c.visit(0x38a408u);c.push(0x38a408u,edi);
    c.visit(0x38a409u);edi=ecx;
    c.visit(0x38a40bu);eax=u32(c.memory,edi+0x18u);
    c.visit(0x38a40eu);esi=0u;logic_flags(c.abi,esi,4u);
    c.visit(0x38a410u);logic_flags(c.abi,eax,4u);
    c.visit(0x38a412u);
    if(eax) {
        c.visit(0x38a418u);c.push(0x38a418u,ebx);
        c.visit(0x38a419u);low16(ebx,u16(c.memory,esp+0x14u));
        c.visit(0x38a41eu);const auto largest=u16(c.memory,eax+0xau);compare_flags(c.abi,largest,ebx,2u);
        c.visit(0x38a422u);
        if(largest>=(ebx&0xffffu)) {
            c.visit(0x38a428u);edx=edi+4u;
            c.visit(0x38a42bu);eax=u32(c.memory,edx);
            c.visit(0x38a42du);compare_flags(c.abi,eax,edx);
            c.visit(0x38a42fu);
            if(eax!=edx) {
                do {
                    c.visit(0x38a435u);const auto refs=u32(c.memory,eax+0xcu);compare_flags(c.abi,refs,0u);
                    c.visit(0x38a439u);
                    if(!refs) {
                        c.visit(0x38a43bu);low16(ecx,u16(c.memory,eax+0xau));
                        c.visit(0x38a43fu);compare_flags(c.abi,ecx,ebx,2u);
                        c.visit(0x38a442u);
                        if((ecx&0xffffu)>=(ebx&0xffffu)) {
                            c.visit(0x38a444u);logic_flags(c.abi,esi,4u);
                            c.visit(0x38a446u);bool keep=esi==0u;
                            if(esi) {
                                c.visit(0x38a448u);const auto prior=u16(c.memory,esi+0xau);compare_flags(c.abi,ecx,prior,2u);
                                c.visit(0x38a44cu);keep=(ecx&0xffffu)<prior;
                            }
                            if(keep) {c.visit(0x38a44eu);esi=eax;}
                        }
                    }
                    c.visit(0x38a450u);eax=u32(c.memory,eax);
                    c.visit(0x38a452u);compare_flags(c.abi,eax,edx);
                    c.visit(0x38a454u);
                } while(eax!=edx);
                c.visit(0x38a456u);logic_flags(c.abi,esi,4u);
                c.visit(0x38a458u);
                if(esi) {
                    c.visit(0x38a45au);const auto length=u16(c.memory,esi+0xau);compare_flags(c.abi,ebx,length,2u);
                    c.visit(0x38a45eu);
                    if((ebx&0xffffu)<length) {
                        c.visit(0x38a460u);c.push(0x38a460u,u32(c.memory,edi+0xcu));
                        c.visit(0x38a463u);c.push(0x38a463u,0x38a468u);sdk_packet::unlink_packet(c);
                        c.visit(0x38a468u);ecx=0u;logic_flags(c.abi,ecx,4u);
                        c.visit(0x38a46au);low16(ecx,u16(c.memory,esi+0xau));
                        c.visit(0x38a46eu);low16(ecx,flags.minus(ecx,ebx,2u));save_flags(c,flags);
                        c.visit(0x38a471u);c.push(0x38a471u,esi);
                        c.visit(0x38a472u);c.push(0x38a472u,ecx);
                        c.visit(0x38a473u);ecx=0u;logic_flags(c.abi,ecx,4u);
                        c.visit(0x38a475u);low16(ecx,u16(c.memory,esi+8u));
                        c.visit(0x38a479u);low16(ecx,flags.plus(ecx,ebx,2u));save_flags(c,flags);
                        c.visit(0x38a47cu);c.push(0x38a47cu,ecx);
                        c.visit(0x38a47du);c.push(0x38a47du,eax);
                        c.visit(0x38a47eu);ecx=edi;
                        c.visit(0x38a480u);c.push(0x38a480u,0x38a485u);split_mapping_row(c);
                        c.visit(0x38a485u);store16(c.memory,c.observe,0x38a485u,esi+0xau,ebx);
                    }
                    c.visit(0x38a489u);eax=u32(c.memory,esp+0x10u);
                    c.visit(0x38a48du);ecx=u16(c.memory,esi+0xau);
                    c.visit(0x38a491u);store(c.memory,c.observe,0x38a491u,esi+0xcu,1u);
                    c.visit(0x38a498u);store(c.memory,c.observe,0x38a498u,esi+0x10u,eax);
                    c.visit(0x38a49bu);eax=u32(c.memory,edi+0x1cu);
                    c.visit(0x38a49eu);const auto free=flags.minus(u32(c.memory,eax),ecx,4u);save_flags(c,flags);
                    store(c.memory,c.observe,0x38a49eu,eax,free);
                    c.visit(0x38a4a0u);const auto cached=u32(c.memory,edi+0x18u);compare_flags(c.abi,esi,cached);
                    c.visit(0x38a4a3u);
                    if(esi==cached) {
                        c.visit(0x38a4a5u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a4a5u,edi+0x18u,0u);
                        c.visit(0x38a4a9u);edx=edi+4u;
                        c.visit(0x38a4acu);eax=u32(c.memory,edx);
                        c.visit(0x38a4aeu);
                        for(;;) {
                            c.visit(0x38a4ccu);compare_flags(c.abi,eax,edx);
                            c.visit(0x38a4ceu);
                            if(eax==edx)break;
                            c.visit(0x38a4b0u);const auto refs=u32(c.memory,eax+0xcu);compare_flags(c.abi,refs,0u);
                            c.visit(0x38a4b4u);
                            if(!refs) {
                                c.visit(0x38a4b6u);ecx=u32(c.memory,edi+0x18u);
                                c.visit(0x38a4b9u);logic_flags(c.abi,ecx,4u);
                                c.visit(0x38a4bbu);bool replace=ecx==0u;
                                if(ecx) {
                                    c.visit(0x38a4bdu);low16(ebx,u16(c.memory,eax+0xau));
                                    c.visit(0x38a4c1u);const auto prior=u16(c.memory,ecx+0xau);compare_flags(c.abi,ebx,prior,2u);
                                    c.visit(0x38a4c5u);replace=(ebx&0xffffu)>prior;
                                }
                                if(replace) {c.visit(0x38a4c7u);store(c.memory,c.observe,0x38a4c7u,edi+0x18u,eax);}
                            }
                            c.visit(0x38a4cau);eax=u32(c.memory,eax);
                        }
                    }
                }
            }
        }
        c.visit(0x38a4d0u);ebx=c.pop();
    }
    c.visit(0x38a4d1u);edi=c.pop();
    c.visit(0x38a4d2u);eax=esi;
    c.visit(0x38a4d4u);esi=c.pop();
    c.visit(0x38a4d5u);pop_return(c.memory,c.abi,8u);
}

inline void publish_page_command(Call &c,std::uint32_t site,std::uint32_t address,std::uint32_t value) {
    if(auto* transport=dynamic_cast<SourceSoundPioActionMemory*>(&c.memory)) {
        std::array<std::byte,4> bytes{};
        for(unsigned i=0;i<bytes.size();++i)bytes[i]=std::byte(value>>(8u*i));
        transport->write_pio_action(site,address,bytes);
        if(c.observe)c.observe({site,address,{},std::vector<std::byte>(bytes.begin(),bytes.end())});
    } else store(c.memory,c.observe,site,address,value);
}

// 38A4F9 pins the entire run, then translates and publishes every page under
// the original per-page device exclusion, in ascending slot order.
inline void publish_mapping_pages(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a4f9u);c.push(0x38a4f9u,ebp);
    c.visit(0x38a4fau);ebp=esp;
    c.visit(0x38a4fcu);c.push(0x38a4fcu,ecx);
    c.visit(0x38a4fdu);c.push(0x38a4fdu,ecx);
    c.visit(0x38a4feu);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a4feu,ebp-4u,0u);
    c.visit(0x38a502u);c.push(0x38a502u,ebx);
    c.visit(0x38a503u);ebx=u32(c.memory,ebp+0x10u);
    c.visit(0x38a506u);c.push(0x38a506u,0u);
    c.visit(0x38a508u);eax=ebx;
    c.visit(0x38a50au);flags.load(c.abi.eflags);eax=flags.shift(eax,12u,4u);save_flags(c,flags);
    c.visit(0x38a50du);c.push(0x38a50du,eax);
    c.visit(0x38a50eu);c.push(0x38a50eu,u32(c.memory,ebp+0xcu));
    c.visit(0x38a511u);const auto lock=u32(c.memory,0x41b7c0u);
    c.push(0x38a511u,0x38a517u);c.owner(0x38a511u,lock,12u);
    c.visit(0x38a517u);logic_flags(c.abi,ebx,4u);
    c.visit(0x38a519u);
    if(ebx) {
        c.visit(0x38a51bu);c.push(0x38a51bu,esi);
        c.visit(0x38a51cu);c.push(0x38a51cu,edi);
        c.visit(0x38a51du);edi=u32(c.memory,ebp+8u);
        do {
            c.visit(0x38a520u);c.push(0x38a520u,u32(c.memory,ebp+0xcu));
            c.visit(0x38a523u);const auto translate=u32(c.memory,0x41b7bcu);
            c.push(0x38a523u,0x38a529u);c.owner(0x38a523u,translate,4u);
            c.visit(0x38a529u);ecx=ebp-8u;
            c.visit(0x38a52cu);esi=eax;
            c.visit(0x38a52eu);c.push(0x38a52eu,0x38a533u);sdk_stop::enter_device_scope(c);
            do {
                c.visit(0x38a533u);eax=u32(c.memory,0xfe820010u);
                c.visit(0x38a538u);eax&=0xfffffffcu;logic_flags(c.abi,eax,4u);
                c.visit(0x38a53bu);compare_flags(c.abi,eax,8u);
                c.visit(0x38a53eu);
            } while(eax<8u);
            c.visit(0x38a540u);publish_page_command(c,0x38a540u,0xfe820804u,edi);
            c.visit(0x38a546u);ecx=ebp-8u;
            c.visit(0x38a549u);publish_page_command(c,0x38a549u,0xfe820808u,esi);
            c.visit(0x38a54fu);c.push(0x38a54fu,0x38a554u);sdk_stop::leave_device_scope(c);
            c.visit(0x38a554u);const auto next=flags.plus(u32(c.memory,ebp+0xcu),0x1000u,4u);save_flags(c,flags);
            store(c.memory,c.observe,0x38a554u,ebp+0xcu,next);
            c.visit(0x38a55bu);edi=flags.increment(edi,4u,false);save_flags(c,flags);
            c.visit(0x38a55cu);ebx=flags.increment(ebx,4u,true);save_flags(c,flags);
            c.visit(0x38a55du);
        } while(ebx);
        c.visit(0x38a55fu);edi=c.pop();
        c.visit(0x38a560u);esi=c.pop();
    }
    c.visit(0x38a561u);ebx=c.pop();
    c.visit(0x38a562u);esp=ebp;ebp=c.pop();
    c.visit(0x38a563u);pop_return(c.memory,c.abi,12u);
}

inline void unpin_mapping_pages(Call &c) {
    auto &eax=c.abi.gp[0];
    Flags flags;
    c.visit(0x38a566u);eax=argument(c.memory,c.abi,1u);
    c.visit(0x38a56au);c.push(0x38a56au,1u);
    c.visit(0x38a56cu);flags.load(c.abi.eflags);eax=flags.shift(eax,12u,4u);save_flags(c,flags);
    c.visit(0x38a56fu);c.push(0x38a56fu,eax);
    c.visit(0x38a570u);c.push(0x38a570u,u32(c.memory,c.abi.gp[4]+0xcu));
    c.visit(0x38a574u);const auto unlock=u32(c.memory,0x41b7c0u);
    c.push(0x38a574u,0x38a57au);c.owner(0x38a574u,unlock,12u);
    c.visit(0x38a57au);pop_return(c.memory,c.abi,8u);
}

inline void recycle_mapping_row(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x3886f2u);eax=argument(c.memory,c.abi,1u);
    c.visit(0x3886f6u);ecx=u32(c.memory,eax);
    c.visit(0x3886f8u);edx=u32(c.memory,eax+4u);
    c.visit(0x3886fbu);store(c.memory,c.observe,0x3886fbu,ecx+4u,edx);
    c.visit(0x3886feu);ecx=u32(c.memory,eax+4u);
    c.visit(0x388701u);edx=u32(c.memory,eax);
    c.visit(0x388703u);store(c.memory,c.observe,0x388703u,ecx,edx);
    c.visit(0x388705u);ecx=argument(c.memory,c.abi,0u);
    c.visit(0x388709u);store(c.memory,c.observe,0x388709u,eax,ecx);
    c.visit(0x38870bu);edx=u32(c.memory,ecx+4u);
    c.visit(0x38870eu);store(c.memory,c.observe,0x38870eu,eax+4u,edx);
    c.visit(0x388711u);store(c.memory,c.observe,0x388711u,ecx+4u,eax);
    c.visit(0x388714u);ecx=u32(c.memory,eax+4u);
    c.visit(0x388717u);store(c.memory,c.observe,0x388717u,ecx,eax);
    c.visit(0x388719u);pop_return(c.memory,c.abi,8u);
}

inline void merge_mapping_rows(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a4d8u);eax=argument(c.memory,c.abi,1u);
    c.visit(0x38a4dcu);low16(edx,u16(c.memory,eax+0xau));
    c.visit(0x38a4e0u);c.push(0x38a4e0u,esi);
    c.visit(0x38a4e1u);esi=u32(c.memory,esp+8u);
    c.visit(0x38a4e5u);const auto pages=flags.plus(u16(c.memory,esi+0xau),edx,2u);save_flags(c,flags);
    store16(c.memory,c.observe,0x38a4e5u,esi+0xau,pages);
    c.visit(0x38a4e9u);c.push(0x38a4e9u,eax);
    c.visit(0x38a4eau);ecx=flags.plus(ecx,0xcu,4u);save_flags(c,flags);
    c.visit(0x38a4edu);c.push(0x38a4edu,ecx);
    c.visit(0x38a4eeu);c.push(0x38a4eeu,0x38a4f3u);recycle_mapping_row(c);
    c.visit(0x38a4f3u);eax=esi;
    c.visit(0x38a4f5u);esi=c.pop();
    c.visit(0x38a4f6u);pop_return(c.memory,c.abi,8u);
}

// 38A82D returns all slots to the pool and joins adjacent free runs.
inline void free_mapping_slots(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a82du);eax=argument(c.memory,c.abi,0u);
    c.visit(0x38a831u);edx=u16(c.memory,eax+0xau);
    c.visit(0x38a835u);c.push(0x38a835u,esi);
    c.visit(0x38a836u);esi=ecx;
    c.visit(0x38a838u);ecx=u32(c.memory,esi+0x1cu);
    c.visit(0x38a83bu);const auto free=flags.plus(u32(c.memory,ecx),edx,4u);save_flags(c,flags);
    store(c.memory,c.observe,0x38a83bu,ecx,free);
    c.visit(0x38a83du);c.push(0x38a83du,edi);
    c.visit(0x38a83eu);edi=esi+4u;
    c.visit(0x38a841u);
    for(;;) {
        c.visit(0x38a852u);ecx=u32(c.memory,eax);
        c.visit(0x38a854u);compare_flags(c.abi,ecx,edi);
        c.visit(0x38a856u);
        if(ecx==edi) {c.visit(0x38a858u);break;}
        c.visit(0x38a843u);const auto refs=u32(c.memory,ecx+0xcu);compare_flags(c.abi,refs,0u);
        c.visit(0x38a847u);
        if(refs)break;
        c.visit(0x38a849u);c.push(0x38a849u,ecx);
        c.visit(0x38a84au);c.push(0x38a84au,eax);
        c.visit(0x38a84bu);ecx=esi;
        c.visit(0x38a84du);c.push(0x38a84du,0x38a852u);merge_mapping_rows(c);
    }
    for(;;) {
        c.visit(0x38a869u);ecx=u32(c.memory,eax+4u);
        c.visit(0x38a86cu);compare_flags(c.abi,ecx,edi);
        c.visit(0x38a86eu);
        if(ecx==edi)break;
        c.visit(0x38a85au);const auto refs=u32(c.memory,ecx+0xcu);compare_flags(c.abi,refs,0u);
        c.visit(0x38a85eu);
        if(refs)break;
        c.visit(0x38a860u);c.push(0x38a860u,eax);
        c.visit(0x38a861u);c.push(0x38a861u,ecx);
        c.visit(0x38a862u);ecx=esi;
        c.visit(0x38a864u);c.push(0x38a864u,0x38a869u);merge_mapping_rows(c);
    }
    c.visit(0x38a870u);ecx=u32(c.memory,esi+0x18u);
    c.visit(0x38a873u);logic_flags(c.abi,ecx,4u);
    c.visit(0x38a875u);bool replace=ecx==0u;
    if(ecx) {
        c.visit(0x38a877u);low16(edx,u16(c.memory,eax+0xau));
        c.visit(0x38a87bu);const auto prior=u16(c.memory,ecx+0xau);compare_flags(c.abi,edx,prior,2u);
        c.visit(0x38a87fu);replace=(edx&0xffffu)>prior;
    }
    if(replace) {c.visit(0x38a881u);store(c.memory,c.observe,0x38a881u,esi+0x18u,eax);}
    c.visit(0x38a884u);edi=c.pop();
    c.visit(0x38a885u);esi=c.pop();
    c.visit(0x38a886u);pop_return(c.memory,c.abi,4u);
}

// 38A93D keeps the host pin until the last reference to the source run.
inline void release_mapping(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38a93du);c.push(0x38a93du,ebp);
    c.visit(0x38a93eu);ebp=esp;
    c.visit(0x38a940u);c.push(0x38a940u,ecx);
    c.visit(0x38a941u);c.push(0x38a941u,ecx);
    c.visit(0x38a942u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38a942u,ebp-4u,0u);
    c.visit(0x38a946u);c.push(0x38a946u,ebx);
    c.visit(0x38a947u);ebx=ecx;
    c.visit(0x38a949u);ecx=ebp-8u;
    c.visit(0x38a94cu);c.push(0x38a94cu,0x38a951u);sdk_stop::enter_device_scope(c);
    c.visit(0x38a951u);eax=u32(c.memory,ebp+8u);
    c.visit(0x38a954u);flags.load(c.abi.eflags);
    const auto refs=flags.increment(u32(c.memory,eax+0xcu),4u,true);save_flags(c,flags);
    store(c.memory,c.observe,0x38a954u,eax+0xcu,refs);
    c.visit(0x38a957u);
    if(!refs) {
        c.visit(0x38a959u);c.push(0x38a959u,esi);
        c.visit(0x38a95au);esi=u32(c.memory,eax+0x10u);
        c.visit(0x38a95du);c.push(0x38a95du,edi);
        c.visit(0x38a95eu);edi=u16(c.memory,eax+0xau);
        c.visit(0x38a962u);c.push(0x38a962u,eax);
        c.visit(0x38a963u);ecx=ebx;
        c.visit(0x38a965u);c.push(0x38a965u,0x38a96au);free_mapping_slots(c);
        c.visit(0x38a96au);ecx=ebp-8u;
        c.visit(0x38a96du);c.push(0x38a96du,0x38a972u);sdk_stop::leave_device_scope(c);
        c.visit(0x38a972u);c.push(0x38a972u,edi);
        c.visit(0x38a973u);c.push(0x38a973u,esi);
        c.visit(0x38a974u);c.push(0x38a974u,0x38a979u);unpin_mapping_pages(c);
        c.visit(0x38a979u);edi=c.pop();
        c.visit(0x38a97au);esi=c.pop();
    }
    c.visit(0x38a97bu);ecx=ebp-8u;
    c.visit(0x38a97eu);c.push(0x38a97eu,0x38a983u);sdk_stop::leave_device_scope(c);
    c.visit(0x38a983u);ebx=c.pop();
    c.visit(0x38a984u);esp=ebp;ebp=c.pop();
    c.visit(0x38a985u);pop_return(c.memory,c.abi,4u);
}

} // namespace halo2::native_tu15_sound::sdk_buffer_dma
