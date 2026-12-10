#pragma once

#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"
#include "audio/native_tu15_sound_pcm_decoder.hpp"

namespace halo2::native_tu15_sound::pcm_output {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;

constexpr std::uint32_t max_frames_per_read=2048u,decoder_end=6u;

inline std::uint32_t add_output_count(Call &c,std::uint32_t site,std::uint32_t cursor,std::uint32_t increment) {
    Flags flags;
    const auto value=flags.plus(u32(c.memory,cursor),increment,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    store(c.memory,c.observe,site,cursor,value);
    return value;
}

// 3915E3 takes an output XMEDIAPACKET. Its status cell receives the
// decoder failure while the public call returns S_OK after notification.
inline void process(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3915e3u,ebp);ebp=esp;esp-=0xcu;
    c.push(0x3915e9u,ebx);ebx=u32(c.memory,ebp+0xcu);
    eax=u32(c.memory,ebx+4u);
    c.push(0x3915f0u,esi);esi=u32(c.memory,ebp+8u);c.push(0x3915f4u,edi);
    edi=2u*u32(c.memory,esi+0x14u);
    if(!edi)throw FormatError("PCM processing requires a valid output frame size");
    const auto capacity=eax/edi;
    eax=capacity;edx=u32(c.memory,ebx);ecx=0;
    store(c.memory,c.observe,0x391602u,ebp-4u,0u);
    store(c.memory,c.observe,0x391605u,ebp-8u,0u);
    store(c.memory,c.observe,0x391608u,ebp+8u,0u);
    store(c.memory,c.observe,0x39160bu,ebp-0xcu,edx);
    compare_flags(c.abi,eax,0u);
    store(c.memory,c.observe,0x391610u,ebp+0xcu,capacity);

    for(std::uint32_t written=0;written<capacity;) {
        const auto needs_input=u32(c.memory,esi+0xc0u);
        compare_flags(c.abi,needs_input,0u);
        if(needs_input) {
            store(c.memory,c.observe,0x391622u,esi+0xc0u,0u);
            eax=u32(c.memory,ebp-4u)+1u;
            store(c.memory,c.observe,0x391629u,ebp-4u,eax);
            const auto yield_interval=u32(c.memory,esi+0xc8u);
            if(!yield_interval)throw FormatError("PCM processing requires a valid yield interval");
            edx=eax%yield_interval;eax/=yield_interval;logic_flags(c.abi,edx,4u);
            if(!edx) {
                c.push(0x39163bu,0x391640u);c.owner(0x39163bu,0x2dbf74u,0u);
            }
            c.push(0x391640u,u32(c.memory,esi+0x34u));
            c.push(0x391643u,0x391648u);c.owner(0x391643u,0x392613u,4u);
            logic_flags(c.abi,eax,4u);
            if(eax) {
                compare_flags(c.abi,eax,decoder_end);
                if(eax!=decoder_end)store(c.memory,c.observe,0x391696u,ebp-8u,0x80004005u);
                break;
            }
        }
        const auto frame_bytes=2u*u32(c.memory,esi+0x14u);
        ecx=u32(c.memory,ebp-0xcu)+written*frame_bytes;
        edi=capacity-written;eax=max_frames_per_read;
        compare_flags(c.abi,edi,eax);
        edi=std::min(edi,eax);
        c.push(0x39166au,edi);c.push(0x39166bu,0u);c.push(0x39166du,ecx);
        c.push(0x39166eu,u32(c.memory,esi+0x34u));
        c.push(0x391671u,0x391676u);c.owner(0x391671u,0x392790u,16u);
        compare_flags(c.abi,eax,edi);
        if(eax>edi)throw FormatError("PCM decoder returned more frames than its packet admits");
        if(eax<edi)store(c.memory,c.observe,0x39167au,esi+0xc0u,1u);
        written=add_output_count(c,0x391684u,ebp+8u,eax);
        eax=written;compare_flags(c.abi,eax,capacity);
    }
    const auto completed=u32(c.memory,ebx+8u);
    compare_flags(c.abi,completed,0u);
    if(completed) {
        eax=2u*u32(c.memory,esi+0x14u)*u32(c.memory,ebp+8u);ecx=completed;
        store(c.memory,c.observe,0x3916afu,completed,eax);
    }
    eax=u32(c.memory,ebx+0x10u);
    logic_flags(c.abi,eax,4u);
    if(eax) {
        c.push(0x3916b8u,eax);c.push(0x3916b9u,0x3916beu);c.owner(0x3916b9u,0x2e0249u,4u);
    }
    ebx=u32(c.memory,ebx+0xcu);
    logic_flags(c.abi,ebx,4u);
    if(ebx) {
        eax=u32(c.memory,ebp-8u);
        store(c.memory,c.observe,0x3916c8u,ebx,eax);
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();eax=0;logic_flags(c.abi,eax,4u);
    esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

// 391AAA consumes the remaining file tail in bytes, preserving the packet
// status and completed count written by the decoder.
inline void zero_file_tail(Call &c) {
    auto &m=c.memory;
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391aaau,esi);esi=ecx;
    const auto pending=u32(m,esi+0x58u);
    compare_flags(c.abi,pending,0u);
    if(!pending) {
        c.push(0x391ab3u,u32(m,esi+0x10u));c.push(0x391ab6u,0x391abbu);
        c.owner(0x391ab6u,0x391928u,4u);
        const auto product=eax*u32(m,0x3aa6b8u);
        edx=product%1000u;
        eax=(product/1000u)*u32(m,esi+0x14u)*2u;
        store(m,c.observe,0x391ad1u,esi+0x58u,eax);
    }
    eax=u32(m,esi+0x58u);c.push(0x391ad7u,ebx);c.push(0x391ad8u,edi);
    edi=u32(m,esp+16u);ecx=u32(m,edi+4u);edx=std::min(eax,ecx);
    edi=u32(m,edi);ebx=edx;ecx=edx>>2u;eax=0;
    const auto direction=(c.abi.eflags&0x400u)?0xffffffffu:1u;
    for(;ecx;--ecx,edi+=direction*4u)store(m,c.observe,0x391af3u,edi,0u);
    for(ecx=ebx&3u;ecx;--ecx,edi+=direction)store8(m,c.observe,0x391afau,edi,0u);
    Flags flags;
    const auto remaining=flags.minus(u32(m,esi+0x58u),edx,4u);
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
    store(m,c.observe,0x391afcu,esi+0x58u,remaining);
    edi=c.pop();ebx=c.pop();
    if(!remaining) {
        store(m,c.observe,0x391b03u,esi+8u,0u);
        logic_flags(c.abi,0u,4u);
    }
    esi=c.pop();pop_return(m,c.abi,4u);
}

inline void submit_async(Call &c) {
    auto &m=c.memory;
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebx+0x7cu;c.push(0x391b5fu,eax);
    store(m,c.observe,0x391b60u,ebp+8u,eax);
    c.push(0x391b63u,0x391b69u);c.owner(0x391b63u,u32(m,0x41b680u),4u);
    eax=ebx+0xacu;
    const auto first=u32(m,eax);
    compare_flags(c.abi,first,eax);
    if(first==eax)esi=0x8007000eu;
    else {
        eax=u32(m,ebx+0xb0u);ecx=u32(m,eax);edx=u32(m,eax+4u);esi=u32(m,ebp+16u);
        store(m,c.observe,0x391b96u,edx,ecx);
        store(m,c.observe,0x391b98u,ecx+4u,edx);
        store(m,c.observe,0x391b9bu,ebx+0xa0u,u32(m,ebx+0xa0u)+1u);
        store(m,c.observe,0x391ba1u,eax+8u,ebx);
        c.push(0x391ba4u,6u);edi=eax+12u;ecx=c.pop();
        const auto stride=(c.abi.eflags&0x400u)?std::uint32_t(-4):4u;
        for(;ecx;--ecx,edi+=stride,esi+=stride)store(m,c.observe,0x391baau,edi,u32(m,esi));
        ecx=ebx+0xb4u;edx=u32(m,ecx+4u);
        const auto next=u32(m,ecx);
        compare_flags(c.abi,next,ecx);
        store(m,c.observe,0x391bb7u,eax+4u,edx);
        store(m,c.observe,0x391bbau,eax,ecx);
        store(m,c.observe,0x391bbcu,edx,eax);
        store(m,c.observe,0x391bbeu,ecx+4u,eax);
        if(next!=ecx) {
            c.push(0x391bc3u,u32(m,ebp+8u));c.push(0x391bc6u,0x391bccu);
            c.owner(0x391bc6u,u32(m,0x41b67cu),4u);
            eax=u32(m,u32(m,ebp+16u)+12u);
            logic_flags(c.abi,eax,4u);
            if(eax)store(m,c.observe,0x391bd6u,eax,0x8000000au);
            eax=0;logic_flags(c.abi,eax,4u);
            return;
        }
        esi=0;logic_flags(c.abi,esi,4u);
    }
    c.push(0x391b78u,u32(m,ebp+8u));c.push(0x391b7bu,0x391b81u);
    c.owner(0x391b7bu,u32(m,0x41b67cu),4u);eax=esi;
}

// 391B2B is the callback media object's authored Process slot. The callback
// object calls the synchronous decoder directly. File objects first update
// their read position, while asynchronous objects queue the original packet.
inline void submit(Call &c) {
    auto &m=c.memory;
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391b2bu,ebp);ebp=esp;c.push(0x391b2eu,ebx);ebx=u32(m,ebp+8u);
    eax=u32(m,ebx+0xc4u);c.push(0x391b38u,esi);esi=0;
    compare_flags(c.abi,eax,esi);
    if(!eax && u32(m,ebx+0x60u)==0xffffffffu) {
        compare_flags(c.abi,0xffffffffu,0xffffffffu);
        c.push(0x391b45u,u32(m,ebp+16u));c.push(0x391b48u,ebx);
        c.push(0x391b49u,0x391b4eu);c.owner(0x391b49u,0x3915e3u,8u);
    } else {
        c.push(0x391b55u,edi);
        if(eax)submit_async(c);
        else {
            c.push(0x391be4u,esi);c.push(0x391be5u,esi);c.push(0x391be6u,u32(m,ebx+0xa4u));
            ecx=ebx;c.push(0x391beeu,u32(m,ebx+0x38u));
            c.push(0x391bf1u,0x391bf6u);c.owner(0x391bf1u,0x3916d3u,16u);
            compare_flags(c.abi,eax,esi);
            if(pcm_bits::signed_word(eax)>=pcm_bits::signed_word(esi)) {
                c.push(0x391bfau,u32(m,ebp+16u));c.push(0x391bfdu,ebx);
                c.push(0x391bfeu,0x391c03u);c.owner(0x391bfeu,0x3915e3u,8u);
                edi=eax;compare_flags(c.abi,edi,esi);
                if(pcm_bits::signed_word(edi)>=pcm_bits::signed_word(esi)) {
                    const auto tail=u32(m,ebx+8u);
                    compare_flags(c.abi,tail,esi);
                    if(tail!=esi) {
                        c.push(0x391c0eu,u32(m,ebp+16u));ecx=ebx;
                        c.push(0x391c13u,0x391c18u);c.owner(0x391c13u,0x391aaau,4u);
                    }
                }
                eax=edi;
            }
        }
        edi=c.pop();
    }
    esi=c.pop();ebx=c.pop();ebp=c.pop();pop_return(m,c.abi,12u);
}

// 392790 accepts an interleaved destination or planar stereo destinations.
// The codec initially writes the planar request in interleaved form into
// the first buffer. The forward split follows the original word order.
inline void read_samples(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392790u,ebp);ebp=esp;eax=u32(c.memory,ebp+0x14u);
    c.push(0x392796u,esi);c.push(0x392797u,edi);edi=u32(c.memory,ebp+8u);
    logic_flags(c.abi,edi,4u);
    store(c.memory,c.observe,0x39279du,ebp+0x14u,eax);
    bool available=edi!=0;
    if(available) {
        ecx=u32(c.memory,edi+0x158u);logic_flags(c.abi,ecx,4u);available=ecx!=0;
    }
    if(available) {
        esi=u32(c.memory,ebp+0xcu);logic_flags(c.abi,esi,4u);available=esi!=0;
    }
    if(available) {
        edx=u32(c.memory,ebp+0x10u);logic_flags(c.abi,edx,4u);c.push(0x3927c4u,ebx);
        bool separate=false;
        const auto channels=u16(c.memory,edi+0x38u);
        if(edx) {
            ebx=esi+2u;compare_flags(c.abi,edx,ebx);
            if(edx!=ebx) {
                compare_flags(c.abi,channels,1u,2u);
                separate=channels>1u;
            }
        }
        const auto requested=eax;
        const auto bytes=2u*channels*requested;
        if(separate) {
            store(c.memory,c.observe,0x3927d5u,ebp+8u,edx);
            ebx=esi;
            store(c.memory,c.observe,0x3927e2u,ebp+0x14u,(requested&0xffffu)>>1u);
        }
        edx=bytes;
        c.push(separate?0x3927eeu:0x392836u,edx);
        c.push(separate?0x3927efu:0x392837u,esi);
        eax=ebp+0x14u;c.push(separate?0x3927f3u:0x39283bu,eax);
        c.push(separate?0x3927f4u:0x39283cu,ecx);
        const auto invoke=separate?0x3927f5u:0x39283du;
        c.push(invoke,invoke+5u);c.owner(invoke,0x3942acu,16u);
        const auto produced=u16(c.memory,ebp+0x14u);
        if(separate && !eax && produced) {
            if(produced>((requested&0xffffu)>>1u))throw FormatError("PCM decoder exceeded its stereo split extent");
            store(c.memory,c.observe,0x39280au,ebp+0xcu,produced);
            for(std::uint32_t remaining=produced;remaining;--remaining) {
                low16(ecx,u16(c.memory,esi));
                edx=u32(c.memory,ebp+8u);
                store(c.memory,c.observe,0x392814u,ebp+8u,edx+2u);
                esi+=2u;
                store16(c.memory,c.observe,0x392819u,ebx,ecx);
                low16(ecx,u16(c.memory,esi));ebx+=2u;esi+=2u;
                store(c.memory,c.observe,0x392823u,ebp+0xcu,remaining-1u);
                store16(c.memory,c.observe,0x392826u,edx,ecx);
            }
        }
        eax=produced;
        add_output_count(c,0x392846u,edi+0x154u,eax);
        ebx=c.pop();
    } else {eax=0;logic_flags(c.abi,eax,4u);}
    edi=c.pop();esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,16u);
}

// 3942AC unwraps the codec handle before asking it for PCM words.
inline void read_from_handle(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0u);
    logic_flags(c.abi,eax,4u);
    if(eax) {eax=u32(c.memory,eax);logic_flags(c.abi,eax,4u);}
    if(eax) {
        c.push(0x3942bau,u32(c.memory,esp+0x10u));
        c.push(0x3942beu,u32(c.memory,esp+0x10u));
        c.push(0x3942c2u,u32(c.memory,esp+0x10u));c.push(0x3942c6u,eax);
        c.push(0x3942c7u,0x3942ccu);c.owner(0x3942c7u,0x394935u,16u);
    } else eax=0x80070057u;
    pop_return(c.memory,c.abi,16u);
}

inline void read_ready_codec(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x394935u,ebp);ebp=esp;ecx=u32(c.memory,ebp+8u);
    edx=u32(c.memory,ecx+0x14u);eax=0;
    compare_flags(c.abi,edx,1u);
    if(edx!=1u)compare_flags(c.abi,edx,2u);
    if(edx==1u || edx==2u) {
        c.push(0x394952u,u32(c.memory,ebp+0x14u));
        c.push(0x394955u,u32(c.memory,ebp+0x10u));
        c.push(0x394958u,u32(c.memory,ebp+0xcu));
        c.push(0x39495bu,u32(c.memory,ecx));
        c.push(0x39495du,0x394962u);c.owner(0x39495du,0x396b38u,16u);
    } else {
        ecx=u32(c.memory,ebp+0xcu);
        store16(c.memory,c.observe,0x39494du,ecx,0u);
    }
    ebp=c.pop();pop_return(c.memory,c.abi,16u);
}

// 396B38 bounds the frame count by both the destination extent and the
// signed sample-count field consumed by the configured output method.
inline void read_workspace(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x396b38u,ebp);ebp=esp;eax=u32(c.memory,ebp+0xcu);
    c.push(0x396b3eu,ebx);ebx=u32(c.memory,ebp+0x14u);
    c.push(0x396b42u,esi);esi=u32(c.memory,ebp+8u);
    c.push(0x396b46u,edi);edi=u16(c.memory,eax);ebx>>=1u;
    for(;;) {
        const auto channels=u16(c.memory,esi+0x58u);
        if(!channels)throw FormatError("PCM workspace has no output channels");
        edx=ebx%channels;eax=std::min(edi,ebx/channels);ecx=0x7fffu;
        compare_flags(c.abi,eax,ecx);
        store(c.memory,c.observe,0x396b63u,ebp+0x14u,eax);
        if(eax>=ecx)store(c.memory,c.observe,0x396b68u,ebp+0x14u,ecx);
        c.push(0x396b6bu,0u);eax=ebp+0x14u;c.push(0x396b70u,eax);
        c.push(0x396b71u,u32(c.memory,ebp+0x10u));c.push(0x396b74u,esi);
        c.push(0x396b75u,0x396b7bu);
        c.owner(0x396b75u,u32(c.memory,esi+0x3f8u),16u);
        eax=s16(c.memory,ebp+0x14u);edi-=eax;
        compare_flags(c.abi,eax,0u,2u);
        if(!eax)break;
        const auto transform=u32(c.memory,esi+0x3b8u);
        compare_flags(c.abi,transform,0u);
        if(transform) {
            c.push(0x396b91u,u32(c.memory,ebp+0x10u));eax=u16(c.memory,esi+0x58u);
            c.push(0x396b9au,eax);eax=ebp+0x14u;
            c.push(0x396b9eu,eax);c.push(0x396b9fu,esi);
            c.push(0x396ba0u,0x396ba5u);c.owner(0x396ba0u,0x3965a0u,16u);
        }
        const auto produced=u16(c.memory,ebp+0x14u);
        compare_flags(c.abi,produced,0u,2u);
        if(produced)break;
        logic_flags(c.abi,edi,4u);
        if(!edi)break;
    }
    const auto state=u32(c.memory,esi+0x48u);
    compare_flags(c.abi,state,3u);
    if(state==3u)store(c.memory,c.observe,0x396bb6u,esi+0x48u,1u);
    eax=u32(c.memory,ebp+0xcu);low16(ecx,u16(c.memory,ebp+0x14u));
    edi=c.pop();esi=c.pop();
    store16(c.memory,c.observe,0x396bc6u,eax,ecx);
    eax=0;logic_flags(c.abi,eax,4u);ebx=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_output

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_output_kernels() {
    using namespace pcm_output;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x391b2bu,run<submit>,{0xffu,0u,0xffu},true},
        {0x391aaau,run<zero_file_tail>,{0xffu,0u,0xffu},true},
        {0x3915e3u,run<process>,{0xf9u,0u,0xffu},true},
        {0x392790u,run<read_samples>,{0xf9u,0u,0xffu},true},
        {0x3942acu,run<read_from_handle>,{0xf9u,0u,0xffu},true},
        {0x394935u,run<read_ready_codec>,{0xf9u,0u,0xffu},true},
        {0x396b38u,run<read_workspace>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
