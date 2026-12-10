#pragma once

#include "audio/native_tu15_sound_sdk_buffer_restart.hpp"
#include "audio/native_tu15_sound_sdk_heap.hpp"

namespace halo2::native_tu15_sound::sdk_buffer_callbacks {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;
using sdk_packet_dma::save_flags;

// 38B202 requests release for each hardware slot of a playing voice.
// The owner supplies the command FIFO and the original slot order is retained.
inline void release_playing_voice(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38b202u);c.push(0x38b202u,ebp);
    c.visit(0x38b203u);ebp=esp;
    c.visit(0x38b205u);c.push(0x38b205u,ecx);
    c.visit(0x38b206u);c.push(0x38b206u,ecx);
    c.visit(0x38b207u);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38b207u,ebp-4u,0u);
    c.visit(0x38b20bu);c.push(0x38b20bu,esi);
    c.visit(0x38b20cu);esi=ecx;
    c.visit(0x38b20eu);ecx=ebp-8u;
    c.visit(0x38b211u);c.push(0x38b211u,0x38b216u);sdk_stop::enter_device_scope(c);
    c.visit(0x38b216u);ecx=esi+0x12u;
    c.visit(0x38b219u);low8(eax,u8(c.memory,ecx));
    c.visit(0x38b21bu);low8(eax,eax&3u);logic_flags(c.abi,eax);
    c.visit(0x38b21du);compare_flags(c.abi,eax,3u,1u);
    c.visit(0x38b21fu);
    if((eax&0xffu)==3u) {
        c.visit(0x38b221u);low16(edx,8u);
        c.visit(0x38b225u);c.push(0x38b225u,0x38b22au);sdk_packet::update_voice_flags<true>(c);
        c.visit(0x38b22au);eax=u8(c.memory,esi+0x64u);
        c.visit(0x38b22eu);const auto control=u8(c.memory,esi+0x16u)&0x7fu;
        logic_flags(c.abi,control);store8(c.memory,c.observe,0x38b22eu,esi+0x16u,control);
        c.visit(0x38b232u);ecx=eax*3u;
        do {
            c.visit(0x38b235u);edx=u32(c.memory,0xfe820010u);
            c.visit(0x38b23bu);flags.load(c.abi.eflags);edx=flags.right(edx,2u,4u,false);save_flags(c,flags);
            c.visit(0x38b23eu);compare_flags(c.abi,edx,ecx);
            c.visit(0x38b240u);
        } while(edx<ecx);
        c.visit(0x38b242u);edx=0u;logic_flags(c.abi,edx,4u);
        c.visit(0x38b244u);logic_flags(c.abi,eax,4u);
        c.visit(0x38b246u);
        if(eax) {
            c.visit(0x38b248u);eax=esi+0xcu;
            do {
                c.visit(0x38b24bu);logic_flags(c.abi,edx,4u);
                c.visit(0x38b24du);ecx=u16(c.memory,eax);
                c.visit(0x38b250u);store(c.memory,c.observe,0x38b250u,0xfe8202f8u,ecx);
                c.visit(0x38b256u);ecx=u32(c.memory,esi+0x14u);
                c.visit(0x38b259u);
                if(edx) {c.visit(0x38b25bu);ecx|=0x400000u;logic_flags(c.abi,ecx,4u);}
                c.visit(0x38b261u);store(c.memory,c.observe,0x38b261u,0xfe820304u,ecx);
                c.visit(0x38b267u);ecx=u16(c.memory,eax);
                c.visit(0x38b26au);store(c.memory,c.observe,0x38b26au,0xfe82012cu,ecx);
                c.visit(0x38b270u);ecx=u8(c.memory,esi+0x64u);
                flags.load(c.abi.eflags);
                c.visit(0x38b274u);edx=flags.increment(edx,4u,false);save_flags(c,flags);
                c.visit(0x38b275u);eax=flags.increment(eax,4u,false);save_flags(c,flags);
                c.visit(0x38b276u);eax=flags.increment(eax,4u,false);save_flags(c,flags);
                c.visit(0x38b277u);compare_flags(c.abi,edx,ecx);
                c.visit(0x38b279u);
            } while(edx<ecx);
        }
    }
    c.visit(0x38b27bu);ecx=ebp-8u;
    c.visit(0x38b27eu);c.push(0x38b27eu,0x38b283u);sdk_stop::leave_device_scope(c);
    c.visit(0x38b283u);esi=c.pop();
    c.visit(0x38b284u);esp=ebp;ebp=c.pop();
    c.visit(0x38b285u);pop_return(c.memory,c.abi);
}

// 38B93A latches the selected slot before reading its current sample count
// from the voice DMA table. Packed formats use the SDK block conversion.
inline void read_voice_cursor(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38b93au);c.push(0x38b93au,ebp);
    c.visit(0x38b93bu);ebp=esp;
    c.visit(0x38b93du);c.push(0x38b93du,ecx);
    c.visit(0x38b93eu);c.push(0x38b93eu,ecx);
    c.visit(0x38b93fu);c.push(0x38b93fu,esi);
    c.visit(0x38b940u);c.push(0x38b940u,edi);
    c.visit(0x38b941u);esi=ecx;
    c.visit(0x38b943u);edi=0u;logic_flags(c.abi,edi,4u);
    c.visit(0x38b945u);ecx=ebp-8u;
    c.visit(0x38b948u);store(c.memory,c.observe,0x38b948u,ebp-4u,edi);
    c.visit(0x38b94bu);c.push(0x38b94bu,0x38b950u);sdk_stop::enter_device_scope(c);
    c.visit(0x38b950u);eax=0u;logic_flags(c.abi,eax,4u);
    c.visit(0x38b952u);eax=1u;logic_flags(c.abi,eax,4u);
    c.visit(0x38b953u);const auto allocated=u8(c.memory,esi+0x12u)&eax;logic_flags(c.abi,allocated);
    c.visit(0x38b956u);
    if(allocated) {
        c.visit(0x38b958u);ecx=u8(c.memory,esi+0x64u);
        c.visit(0x38b95cu);ecx=u16(c.memory,esi+ecx*2u+0xau);
        c.visit(0x38b961u);edx=u32(c.memory,0x391390u);
        c.visit(0x38b967u);flags.load(c.abi.eflags);ecx=flags.shift(ecx,7u,4u);save_flags(c,flags);
        c.visit(0x38b96au);const auto inactive=u32(c.memory,ecx+edx+0x54u)&0x100000u;logic_flags(c.abi,inactive,4u);
        c.visit(0x38b972u);
        if(!inactive) {
            do {
                c.visit(0x38b974u);ecx=u32(c.memory,0xfe820010u);
                c.visit(0x38b97au);ecx&=~3u;logic_flags(c.abi,ecx,4u);
                c.visit(0x38b97du);compare_flags(c.abi,ecx,12u);
                c.visit(0x38b980u);
            } while(ecx<12u);
            c.visit(0x38b982u);ecx=u16(c.memory,esi+0xcu);
            c.visit(0x38b986u);store(c.memory,c.observe,0x38b986u,0xfe8202f8u,ecx);
            c.visit(0x38b98cu);store(c.memory,c.observe,0x38b98cu,0xfe8202fcu,eax);
            c.visit(0x38b991u);eax=u16(c.memory,esi+0xcu);
            c.visit(0x38b995u);ecx=u32(c.memory,0x391390u);
            c.visit(0x38b99bu);flags.load(c.abi.eflags);eax=flags.shift(eax,7u,4u);save_flags(c,flags);
            c.visit(0x38b99eu);eax=u32(c.memory,eax+ecx+0x58u);
            c.visit(0x38b9a2u);eax&=0xffffffu;logic_flags(c.abi,eax,4u);
            c.visit(0x38b9a7u);c.push(0x38b9a7u,eax);
            c.visit(0x38b9a8u);ecx=esi;
            c.visit(0x38b9aau);store(c.memory,c.observe,0x38b9aau,0xfe8202fcu,edi);
            c.visit(0x38b9b0u);c.push(0x38b9b0u,0x38b9b5u);sdk_packet_dma::samples_to_bytes(c);
            c.visit(0x38b9b5u);edi=eax;
        }
    }
    c.visit(0x38b9b7u);ecx=ebp-8u;
    c.visit(0x38b9bau);c.push(0x38b9bau,0x38b9bfu);sdk_stop::leave_device_scope(c);
    c.visit(0x38b9bfu);eax=edi;
    c.visit(0x38b9c1u);edi=c.pop();
    c.visit(0x38b9c2u);esi=c.pop();
    c.visit(0x38b9c3u);esp=ebp;ebp=c.pop();
    c.visit(0x38b9c4u);pop_return(c.memory,c.abi);
}

// 38C9F8 exposes independent byte cursors. The write cursor takes the
// larger of one 32-sample step or the authored lead, then wraps in its range.
inline void read_buffer_position(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38c9f8u);c.push(0x38c9f8u,ebp);
    c.visit(0x38c9f9u);ebp=esp;
    c.visit(0x38c9fbu);c.push(0x38c9fbu,ecx);
    c.visit(0x38c9fcu);c.push(0x38c9fcu,ecx);
    c.visit(0x38c9fdu);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38c9fdu,ebp-4u,0u);
    c.visit(0x38ca01u);c.push(0x38ca01u,ebx);
    c.visit(0x38ca02u);c.push(0x38ca02u,esi);
    c.visit(0x38ca03u);esi=ecx;
    c.visit(0x38ca05u);c.push(0x38ca05u,edi);
    c.visit(0x38ca06u);ecx=ebp-8u;
    c.visit(0x38ca09u);c.push(0x38ca09u,0x38ca0eu);sdk_stop::enter_device_scope(c);
    c.visit(0x38ca0eu);low8(eax,u8(c.memory,esi+0x12u));
    c.visit(0x38ca11u);low8(eax,eax&3u);logic_flags(c.abi,eax);
    c.visit(0x38ca13u);compare_flags(c.abi,eax,3u,1u);
    c.visit(0x38ca15u);
    if((eax&0xffu)==3u) {
        c.visit(0x38ca1bu);ecx=esi;
        c.visit(0x38ca1du);c.push(0x38ca1du,0x38ca22u);read_voice_cursor(c);
        c.visit(0x38ca22u);ebx=eax;
        c.visit(0x38ca24u);eax=u32(c.memory,ebp+8u);
        c.visit(0x38ca27u);logic_flags(c.abi,eax,4u);
        c.visit(0x38ca29u);
        if(eax) {c.visit(0x38ca2bu);store(c.memory,c.observe,0x38ca2bu,eax,ebx);}
        c.visit(0x38ca2du);edi=u32(c.memory,ebp+0xcu);
        c.visit(0x38ca30u);logic_flags(c.abi,edi,4u);
        c.visit(0x38ca32u);
        if(edi) {
            c.visit(0x38ca38u);c.push(0x38ca38u,0x20u);
            c.visit(0x38ca3au);ecx=esi;
            c.visit(0x38ca3cu);c.push(0x38ca3cu,0x38ca41u);sdk_packet_dma::samples_to_bytes(c);
            c.visit(0x38ca41u);ecx=u32(c.memory,esi+0x80u);
            c.visit(0x38ca47u);ecx=u32(c.memory,ecx+0x14u);
            c.visit(0x38ca4au);compare_flags(c.abi,eax,ecx);
            c.visit(0x38ca4cu);
            if(eax<ecx) {c.visit(0x38ca4eu);eax=ecx;}
            c.visit(0x38ca50u);eax=flags.plus(eax,ebx,4u);save_flags(c,flags);
            c.visit(0x38ca52u);store(c.memory,c.observe,0x38ca52u,edi,eax);
            c.visit(0x38ca54u);const auto looping=u16(c.memory,esi+0x12u)&0x200u;logic_flags(c.abi,looping,2u);
            c.visit(0x38ca5au);bool in_loop=false;
            if(looping) {
                c.visit(0x38ca5cu);ecx=u32(c.memory,esi+0x80u);
                c.visit(0x38ca62u);const auto start=u32(c.memory,ecx+0xccu);compare_flags(c.abi,ebx,start);
                c.visit(0x38ca68u);
                if(ebx>=start) {
                    c.visit(0x38ca6au);edx=u32(c.memory,ecx+0xd0u);
                    c.visit(0x38ca70u);edx=flags.plus(edx,u32(c.memory,ecx+0xccu),4u);save_flags(c,flags);
                    c.visit(0x38ca76u);compare_flags(c.abi,ebx,edx);
                    c.visit(0x38ca78u);in_loop=ebx<edx;
                }
            }
            const auto divide=[&](std::uint32_t site,std::uint32_t size_offset) {
                c.visit(site);const auto size=u32(c.memory,ecx+size_offset);
                if(!size)throw FormatError("Source buffer cursor has a zero-length wrapped extent");
                edx=eax%size;eax/=size;
            };
            if(in_loop) {
                c.visit(0x38ca7au);edx=0u;logic_flags(c.abi,edx,4u);
                divide(0x38ca7cu,0xd0u);
                c.visit(0x38ca82u);store(c.memory,c.observe,0x38ca82u,edi,edx);
                c.visit(0x38ca84u);eax=u32(c.memory,esi+0x80u);
                c.visit(0x38ca8au);eax=u32(c.memory,eax+0xccu);
                c.visit(0x38ca90u);eax=flags.plus(eax,edx,4u);save_flags(c,flags);
                c.visit(0x38ca92u);store(c.memory,c.observe,0x38ca92u,edi,eax);
                c.visit(0x38ca94u);
            } else {
                c.visit(0x38ca96u);ecx=u32(c.memory,esi+0x80u);
                c.visit(0x38ca9cu);edx=0u;logic_flags(c.abi,edx,4u);
                divide(0x38ca9eu,0xc0u);
                c.visit(0x38caa4u);store(c.memory,c.observe,0x38caa4u,edi,edx);
                c.visit(0x38caa6u);
            }
        }
    } else {
        c.visit(0x38caa8u);eax=u32(c.memory,ebp+8u);
        c.visit(0x38caabu);logic_flags(c.abi,eax,4u);
        c.visit(0x38caadu);
        if(eax) {
            c.visit(0x38caafu);ecx=u32(c.memory,esi+0x148u);
            c.visit(0x38cab5u);store(c.memory,c.observe,0x38cab5u,eax,ecx);
        }
        c.visit(0x38cab7u);eax=u32(c.memory,ebp+0xcu);
        c.visit(0x38cabau);logic_flags(c.abi,eax,4u);
        c.visit(0x38cabcu);
        if(eax) {
            c.visit(0x38cabeu);ecx=u32(c.memory,esi+0x148u);
            c.visit(0x38cac4u);store(c.memory,c.observe,0x38cac4u,eax,ecx);
        }
    }
    c.visit(0x38cac6u);ecx=ebp-8u;
    c.visit(0x38cac9u);c.push(0x38cac9u,0x38caceu);sdk_stop::leave_device_scope(c);
    c.visit(0x38caceu);edi=c.pop();
    c.visit(0x38cacfu);esi=c.pop();
    c.visit(0x38cad0u);eax=0u;logic_flags(c.abi,eax,4u);
    c.visit(0x38cad2u);ebx=c.pop();
    c.visit(0x38cad3u);esp=ebp;ebp=c.pop();
    c.visit(0x38cad4u);pop_return(c.memory,c.abi,8u);
}

// 38CB1E advances through the sorted cursor events up to the new byte
// position. The -1 entries belong to stop, even after a loop wraps.
inline void advance_cursor_events(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38cb1eu);c.push(0x38cb1eu,esi);
    c.visit(0x38cb1fu);c.push(0x38cb1fu,edi);
    c.visit(0x38cb20u);edi=u32(c.memory,esp+0xcu);
    c.visit(0x38cb24u);esi=ecx;
    c.visit(0x38cb26u);
    for(;;) {
        c.visit(0x38cb60u);eax=u32(c.memory,esi+0x80u);
        c.visit(0x38cb66u);ecx=u32(c.memory,esi+0x150u);
        c.visit(0x38cb6cu);const auto count=u32(c.memory,eax+0xdcu);compare_flags(c.abi,ecx,count);
        c.visit(0x38cb72u);
        if(ecx>=count)break;
        c.visit(0x38cb28u);eax=u32(c.memory,esi+0x80u);
        c.visit(0x38cb2eu);ecx=u32(c.memory,esi+0x150u);
        c.visit(0x38cb34u);eax=u32(c.memory,eax+0xd8u);
        c.visit(0x38cb3au);eax+=ecx*8u;
        c.visit(0x38cb3du);ecx=u32(c.memory,eax);
        c.visit(0x38cb3fu);compare_flags(c.abi,ecx,0xffffffffu);
        c.visit(0x38cb42u);
        if(ecx==0xffffffffu)break;
        c.visit(0x38cb44u);compare_flags(c.abi,ecx,edi);
        c.visit(0x38cb46u);
        if(ecx>=edi)break;
        c.visit(0x38cb48u);const auto signal=u32(c.memory,esp+0x10u);compare_flags(c.abi,signal,0u);
        c.visit(0x38cb4du);
        if(signal) {
            c.visit(0x38cb4fu);c.push(0x38cb4fu,0u);
            c.visit(0x38cb51u);c.push(0x38cb51u,u32(c.memory,eax+4u));
            c.visit(0x38cb54u);const auto target=u32(c.memory,0x41b724u);
            c.push(0x38cb54u,0x38cb5au);c.owner(0x38cb54u,target,8u);
        }
        c.visit(0x38cb5au);flags.load(c.abi.eflags);
        const auto next=flags.increment(u32(c.memory,esi+0x150u),4u,false);save_flags(c,flags);
        store(c.memory,c.observe,0x38cb5au,esi+0x150u,next);
    }
    c.visit(0x38cb74u);store(c.memory,c.observe,0x38cb74u,esi+0x14cu,edi);
    c.visit(0x38cb7au);edi=c.pop();
    c.visit(0x38cb7bu);esi=c.pop();
    c.visit(0x38cb7cu);pop_return(c.memory,c.abi,8u);
}

inline void signal_stop_events(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38cb7fu);c.push(0x38cb7fu,esi);
    c.visit(0x38cb80u);c.push(0x38cb80u,edi);
    c.visit(0x38cb81u);edi=ecx;
    c.visit(0x38cb83u);eax=u32(c.memory,edi+0x80u);
    c.visit(0x38cb89u);esi=u32(c.memory,eax+0xdcu);
    c.visit(0x38cb8fu);logic_flags(c.abi,esi,4u);
    c.visit(0x38cb91u);
    while(esi) {
        c.visit(0x38cb93u);eax=u32(c.memory,edi+0x80u);
        c.visit(0x38cb99u);eax=u32(c.memory,eax+0xd8u);
        c.visit(0x38cb9fu);eax+=esi*8u;
        c.visit(0x38cba2u);const auto event=u32(c.memory,eax-8u);compare_flags(c.abi,event,0xffffffffu);
        c.visit(0x38cba6u);
        if(event!=0xffffffffu)break;
        c.visit(0x38cba8u);c.push(0x38cba8u,0u);
        c.visit(0x38cbaau);c.push(0x38cbaau,u32(c.memory,eax-4u));
        c.visit(0x38cbadu);const auto target=u32(c.memory,0x41b724u);
        c.push(0x38cbadu,0x38cbb3u);c.owner(0x38cbadu,target,8u);
        c.visit(0x38cbb3u);flags.load(c.abi.eflags);esi=flags.increment(esi,4u,true);save_flags(c,flags);
        c.visit(0x38cbb4u);
    }
    c.visit(0x38cbb6u);edi=c.pop();
    c.visit(0x38cbb7u);esi=c.pop();
    c.visit(0x38cbb8u);pop_return(c.memory,c.abi);
}

// 38CD15 signals through the end and traverses from the loop start when the
// current position wraps. Stop events are emitted after cancelling slot 2.
inline void service_position_events(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38cd15u);c.push(0x38cd15u,ebp);
    c.visit(0x38cd16u);ebp=esp;
    c.visit(0x38cd18u);c.push(0x38cd18u,ecx);
    c.visit(0x38cd19u);c.push(0x38cd19u,esi);
    c.visit(0x38cd1au);esi=ecx;
    c.visit(0x38cd1cu);eax=u32(c.memory,esi+0x80u);
    c.visit(0x38cd22u);const auto count=u32(c.memory,eax+0xdcu);compare_flags(c.abi,count,0u);
    c.visit(0x38cd29u);
    if(count) {
        c.visit(0x38cd2fu);const auto looping=u8(c.memory,esi+0x17u)&2u;logic_flags(c.abi,looping);
        c.visit(0x38cd33u);c.push(0x38cd33u,ebx);
        c.visit(0x38cd34u);c.push(0x38cd34u,edi);
        c.visit(0x38cd35u);
        if(looping) {
            c.visit(0x38cd37u);ebx=u32(c.memory,eax+0xccu);
            c.visit(0x38cd3du);edi=u32(c.memory,eax+0xd0u);
            c.visit(0x38cd43u);edi=flags.plus(edi,ebx,4u);save_flags(c,flags);
            c.visit(0x38cd45u);
        } else {
            c.visit(0x38cd47u);edi=u32(c.memory,eax+0xc8u);
            c.visit(0x38cd4du);ebx=0u;logic_flags(c.abi,ebx,4u);
        }
        c.visit(0x38cd4fu);c.push(0x38cd4fu,0u);
        c.visit(0x38cd51u);eax=ebp-4u;
        c.visit(0x38cd54u);c.push(0x38cd54u,eax);
        c.visit(0x38cd55u);ecx=esi;
        c.visit(0x38cd57u);c.push(0x38cd57u,0x38cd5cu);read_buffer_position(c);
        c.visit(0x38cd5cu);eax=u32(c.memory,esi+0x14cu);
        c.visit(0x38cd62u);auto position=u32(c.memory,ebp-4u);compare_flags(c.abi,position,eax);
        c.visit(0x38cd65u);bool advance=position>eax;
        if(!advance) {
            c.visit(0x38cd67u);compare_flags(c.abi,eax,edi);
            c.visit(0x38cd69u);advance=eax>edi;
            if(!advance) {
                c.visit(0x38cd6bu);position=u32(c.memory,ebp-4u);compare_flags(c.abi,position,eax);
                c.visit(0x38cd6eu);advance=position<eax;
                if(advance) {
                    c.visit(0x38cd70u);c.push(0x38cd70u,1u);
                    c.visit(0x38cd72u);c.push(0x38cd72u,edi);
                    c.visit(0x38cd73u);ecx=esi;
                    c.visit(0x38cd75u);c.push(0x38cd75u,0x38cd7au);advance_cursor_events(c);
                    c.visit(0x38cd7au);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38cd7au,esi+0x150u,0u);
                    c.visit(0x38cd81u);c.push(0x38cd81u,0u);
                    c.visit(0x38cd83u);c.push(0x38cd83u,ebx);
                    c.visit(0x38cd84u);ecx=esi;
                    c.visit(0x38cd86u);c.push(0x38cd86u,0x38cd8bu);advance_cursor_events(c);
                }
            }
        }
        if(advance) {
            c.visit(0x38cd8bu);c.push(0x38cd8bu,1u);
            c.visit(0x38cd8du);c.push(0x38cd8du,u32(c.memory,ebp-4u));
            c.visit(0x38cd90u);ecx=esi;
            c.visit(0x38cd92u);c.push(0x38cd92u,0x38cd97u);advance_cursor_events(c);
        }
        c.visit(0x38cd97u);const auto active=u16(c.memory,esi+0x12u)&0x8002u;logic_flags(c.abi,active,2u);
        c.visit(0x38cd9du);edi=c.pop();
        c.visit(0x38cd9eu);ebx=c.pop();
        c.visit(0x38cd9fu);
        if(!active) {
            c.visit(0x38cda1u);eax=u32(c.memory,esi);
            c.visit(0x38cda3u);c.push(0x38cda3u,2u);
            c.visit(0x38cda5u);ecx=esi;
            c.visit(0x38cda7u);const auto target=u32(c.memory,eax+0x20u);
            c.push(0x38cda7u,0x38cdaau);c.owner(0x38cda7u,target,4u);
            c.visit(0x38cdaau);ecx=esi;
            c.visit(0x38cdacu);c.push(0x38cdacu,0x38cdb1u);signal_stop_events(c);
        }
    }
    c.visit(0x38cdb1u);esi=c.pop();
    c.visit(0x38cdb2u);esp=ebp;ebp=c.pop();
    c.visit(0x38cdb3u);pop_return(c.memory,c.abi);
}

// 38CEB2 distinguishes an envelope release from an immediate stop. It reads
// the current metadata again after the stop and position-event callbacks.
template<bool AllowPlaying>
inline void complete_timed_buffer(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38ceb2u);c.push(0x38ceb2u,ebx);
    c.visit(0x38ceb3u);c.push(0x38ceb3u,esi);
    c.visit(0x38ceb4u);esi=ecx;
    c.visit(0x38ceb6u);low8(eax,u8(c.memory,esi+0x12u));
    c.visit(0x38ceb9u);c.push(0x38ceb9u,edi);
    c.visit(0x38cebau);low8(eax,eax&3u);logic_flags(c.abi,eax);
    c.visit(0x38cebcu);edi=0u;logic_flags(c.abi,edi,4u);
    c.visit(0x38cebeu);ebx=0u;logic_flags(c.abi,ebx,4u);
    c.visit(0x38cec0u);compare_flags(c.abi,eax,3u,1u);
    c.visit(0x38cec2u);
    if((eax&0xffu)==3u) {
        if constexpr(!AllowPlaying)
            throw FormatError("Timed source voice became active before the inactive callback");
        c.visit(0x38cec4u);const auto release=u8(c.memory,esp+0x10u)&1u;logic_flags(c.abi,release);
        c.visit(0x38cec9u);
        if(release) {
            c.visit(0x38cecbu);const auto restart=u8(c.memory,esp+0x10u)&2u;logic_flags(c.abi,restart);
            c.visit(0x38ced0u);
            if(restart) {
                c.visit(0x38ced2u);low16(eax,u16(c.memory,esi+0x12u));
                c.visit(0x38ced6u);low16(eax,eax&0x203u);logic_flags(c.abi,eax,2u);
                c.visit(0x38cedau);compare_flags(c.abi,eax,0x203u,2u);
                c.visit(0x38cedeu);
                if((eax&0xffffu)==0x203u) {
                    c.visit(0x38cee0u);c.push(0x38cee0u,edi);
                    c.visit(0x38cee1u);c.push(0x38cee1u,0x38cee6u);sdk_buffer_restart::restart_buffer(c);
                    c.visit(0x38cee6u);ebx=eax;
                    c.visit(0x38cee8u);compare_flags(c.abi,ebx,edi);
                    c.visit(0x38ceeau);
                }
            }
            if(std::bit_cast<std::int32_t>(ebx)>=0) {
                c.visit(0x38ceecu);ecx=esi;
                c.visit(0x38ceeeu);c.push(0x38ceeeu,0x38cef3u);release_playing_voice(c);
                c.visit(0x38cef3u);
            }
        } else {
            c.visit(0x38cef5u);eax=u32(c.memory,esi+0x80u);
            c.visit(0x38cefbu);const auto mode=u32(c.memory,eax+8u)&0x182000u;logic_flags(c.abi,mode,4u);
            c.visit(0x38cf02u);
            if(!mode) {
                c.visit(0x38cf04u);c.push(0x38cf04u,edi);
                c.visit(0x38cf05u);eax=esi+0x148u;
                c.visit(0x38cf0bu);c.push(0x38cf0bu,eax);
                c.visit(0x38cf0cu);ecx=esi;
                c.visit(0x38cf0eu);c.push(0x38cf0eu,0x38cf13u);read_buffer_position(c);
            }
            c.visit(0x38cf13u);c.push(0x38cf13u,edi);
            c.visit(0x38cf14u);ecx=esi;
            c.visit(0x38cf16u);c.push(0x38cf16u,0x38cf1bu);sdk_stream_lifecycle::stop_voice(c);
            c.visit(0x38cf1bu);ecx=esi;
            c.visit(0x38cf1du);c.push(0x38cf1du,0x38cf22u);service_position_events(c);
            c.visit(0x38cf22u);eax=u32(c.memory,esi+0x80u);
            c.visit(0x38cf28u);const auto notify=u8(c.memory,eax+0xau)&4u;logic_flags(c.abi,notify);
            c.visit(0x38cf2cu);
            if(notify) {
                c.visit(0x38cf2eu);eax=u32(c.memory,esi);
                c.visit(0x38cf30u);c.push(0x38cf30u,edi);
                c.visit(0x38cf31u);c.push(0x38cf31u,edi);
                c.visit(0x38cf32u);c.push(0x38cf32u,edi);
                c.visit(0x38cf33u);c.push(0x38cf33u,1u);
                c.visit(0x38cf35u);ecx=esi;
                c.visit(0x38cf37u);const auto target=u32(c.memory,eax+0x1cu);
                c.push(0x38cf37u,0x38cf3au);c.owner(0x38cf37u,target,16u);
            }
        }
    }
    c.visit(0x38cf3au);edi=c.pop();
    c.visit(0x38cf3bu);esi=c.pop();
    c.visit(0x38cf3cu);eax=ebx;
    c.visit(0x38cf3eu);ebx=c.pop();
    c.visit(0x38cf3fu);pop_return(c.memory,c.abi,4u);
}

inline void detach_buffer_samples(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    Flags flags;
    c.visit(0x38c640u);c.push(0x38c640u,esi);
    c.visit(0x38c641u);c.push(0x38c641u,0u);
    c.visit(0x38c643u);esi=ecx;
    c.visit(0x38c645u);c.push(0x38c645u,0x38c64au);complete_timed_buffer<true>(c);
    c.visit(0x38c64au);ecx=esi;
    c.visit(0x38c64cu);c.push(0x38c64cu,0x38c651u);sdk_stream_lifecycle::wait_for_voice_stop(c);
    c.visit(0x38c651u);ecx=esi+0x12u;
    c.visit(0x38c654u);const auto attached=u16(c.memory,ecx)&0x100u;logic_flags(c.abi,attached,2u);
    c.visit(0x38c659u);
    if(attached) {
        c.visit(0x38c65bu);c.push(0x38c65bu,edi);
        c.visit(0x38c65cu);low16(edx,0xfeffu);
        c.visit(0x38c660u);c.push(0x38c660u,0x38c665u);sdk_packet::update_voice_flags<false>(c);
        c.visit(0x38c665u);edi=esi+0x84u;
        c.visit(0x38c66bu);eax=u32(c.memory,edi);
        c.visit(0x38c66du);logic_flags(c.abi,eax,4u);
        c.visit(0x38c66fu);
        if(eax) {
            c.visit(0x38c671u);ecx=u32(c.memory,esi+8u);
            c.visit(0x38c674u);c.push(0x38c674u,eax);
            c.visit(0x38c675u);ecx=flags.plus(ecx,0x60u,4u);save_flags(c,flags);
            c.visit(0x38c678u);c.push(0x38c678u,0x38c67du);sdk_buffer_dma::release_mapping(c);
            c.visit(0x38c67du);logic_flags(c.abi,0u,4u);store(c.memory,c.observe,0x38c67du,edi,0u);
        }
        c.visit(0x38c680u);edi=c.pop();
    }
    c.visit(0x38c681u);esi=c.pop();
    c.visit(0x38c682u);pop_return(c.memory,c.abi);
}
}

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> sdk_buffer_callback_kernels() {
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x386293u,run<sdk_buffer_storage::set_buffer_extent>,{0xffu,0u,0xffu}},
        {0x38698bu,run<sdk_buffer_storage::set_buffer_storage>,{0xffu,0u,0xffu},true},
        {0x38796cu,run<sdk_heap::allocate_raw_pool>,{0xffu,0u,0xffu},true},
        {0x3879b3u,run<sdk_heap::release_raw_pool>,{0xffu,0u,0xffu},true},
        {0x387a32u,run<sdk_heap::allocate>,{0xffu,0u,0xffu},true},
        {0x387a9au,run<sdk_heap::release>,{0xffu,0u,0xffu},true},
        {0x3886f2u,run<sdk_buffer_dma::recycle_mapping_row>,{0xffu,0u,0xffu}},
        {0x38a2ddu,run<sdk_buffer_dma::split_mapping_row>,{0xffu,0u,0xffu}},
        {0x38a33au,run<sdk_buffer_dma::construct_mapping_pool>,{0xffu,0u,0xffu}},
        {0x38a35au,run<sdk_buffer_dma::destroy_mapping_pool>,{0xffu,0u,0xffu},true},
        {0x38a37cu,run<sdk_buffer_dma::initialize_mapping_pool>,{0xffu,0u,0xffu},true},
        {0x38a407u,run<sdk_buffer_dma::reserve_mapping_slots>,{0xffu,0u,0xffu}},
        {0x38a4d8u,run<sdk_buffer_dma::merge_mapping_rows>,{0xffu,0u,0xffu}},
        {0x38a4f9u,run<sdk_buffer_dma::publish_mapping_pages>,{0xffu,0u,0xffu},true},
        {0x38a566u,run<sdk_buffer_dma::unpin_mapping_pages>,{0xffu,0u,0xffu},true},
        {0x38a687u,run<sdk_arena::allocate>,{0xffu,0u,0xffu},true},
        {0x38a79eu,run<sdk_buffer_storage::retain_buffer_mapping>,{0xffu,0u,0xffu},true},
        {0x38a82du,run<sdk_buffer_dma::free_mapping_slots>,{0xffu,0u,0xffu}},
        {0x38a8a4u,run<sdk_arena::release>,{0xffu,0u,0xffu},true},
        {0x38a93du,run<sdk_buffer_dma::release_mapping>,{0xffu,0u,0xffu},true},
        {0x38b202u,run<sdk_buffer_callbacks::release_playing_voice>,{0xffu,0u,0xffu},true},
        {0x38b93au,run<sdk_buffer_callbacks::read_voice_cursor>,{0xffu,0u,0xffu},true},
        {0x38c9f8u,run<sdk_buffer_callbacks::read_buffer_position>,{0xffu,0u,0xffu},true},
        {0x38cb1eu,run<sdk_buffer_callbacks::advance_cursor_events>,{0xffu,0u,0xffu},true},
        {0x38cb7fu,run<sdk_buffer_callbacks::signal_stop_events>,{0xffu,0u,0xffu},true},
        {0x38c5ceu,run<sdk_buffer_restart::set_sample_address>,{0xffu,0u,0xffu},true},
        {0x38c640u,run<sdk_buffer_callbacks::detach_buffer_samples>,{0xffu,0u,0xffu},true},
        {0x38c683u,run<sdk_buffer_restart::start_at_buffer_origin>,{0xffu,0u,0xffu},true},
        {0x38c7c4u,run<sdk_buffer_restart::start_at_saved_cursor>,{0xffu,0u,0xffu},true},
        {0x38cc5eu,run<sdk_buffer_restart::attach_mapped_samples>,{0xffu,0u,0xffu},true},
        {0x38ccc3u,run<sdk_buffer_restart::attach_fixed_samples>,{0xffu,0u,0xffu},true},
        {0x38cd15u,run<sdk_buffer_callbacks::service_position_events>,{0xffu,0u,0xffu},true},
        {0x38cdb4u,run<sdk_buffer_restart::prepare_buffer>,{0xffu,0u,0xffu},true},
        {0x38ce02u,run<sdk_buffer_restart::restart_buffer>,{0xffu,0u,0xffu},true},
        {0x38ceb2u,run<sdk_buffer_callbacks::complete_timed_buffer<true>>,{0xffu,0u,0xffu},true},
    };
    return entries;
}
}
