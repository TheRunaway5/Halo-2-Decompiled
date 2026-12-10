#pragma once

#include "audio/native_tu15_sound_pcm_decoder.hpp"

namespace halo2::native_tu15_sound::pcm_decode_step {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;

constexpr std::uint32_t packet=3u,payload=4u,plain_payload=5u,ready=6u,draining=7u,
    next_payload=8u,packed_payload=9u;
constexpr std::uint32_t refill=0x80040001u,skip_packet=0x80040002u,short_input=0x80040004u;

inline std::uint32_t finish_payload(Call &c,bool packed) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,esi)+u16(c.memory,esi+0x14cu);
    if(packed) {
        store16(c.memory,c.observe,0x392099u,esi+0x13cu,0u);
        store(c.memory,c.observe,0x3920a0u,esi+0xccu,eax);
        eax=u32(c.memory,esi+0x34u);
        store8(c.memory,c.observe,0x3920a9u,esi+0x140u,1u);
    } else {
        ecx=u16(c.memory,esi+0x13au);
        store(c.memory,c.observe,0x391f98u,esi+0xccu,eax);
        eax=u32(c.memory,esi+0x34u);
        ecx-=eax;
        store(c.memory,c.observe,0x391fa3u,esi+0xd0u,ecx);
    }
    const auto protected_stream=u32(c.memory,esi+0x150u);
    compare_flags(c.abi,protected_stream,0u);
    store(c.memory,c.observe,0x391fafu,esi+0xd4u,1u);
    store(c.memory,c.observe,0x391fb9u,esi+0xd8u,eax);
    if(protected_stream) {
        c.push(0x391fc5u,14u);return c.pop();
    }
    store(c.memory,c.observe,0x3920b5u,esi+0xc8u,ready);
    logic_flags(c.abi,0u,4u);
    return 0u;
}

// 391F1A advances the ASF cursor until an admitted stream payload is
// available, or until the cache or packet parser reports a terminal status.
// ESI is the original register argument and remains live between calls.
inline void next_input_window(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x391f1au,ebx);c.push(0x391f1bu,ebp);c.push(0x391f1cu,edi);
    c.push(0x391f1du,packet);edi=c.pop();c.push(0x391f20u,next_payload);ebp=c.pop();
    ebx=0;
    bool done=false;
    do {
        const auto active=u32(c.memory,esi+0xc8u);
        switch(active) {
        case packet: {
            eax=u32(c.memory,esi+4u);
            const auto last=u32(c.memory,esi+0x24u);
            compare_flags(c.abi,eax,last);
            if(eax>last) {c.push(0x3920c3u,6u);eax=c.pop();done=true;break;}
            ecx=u32(c.memory,esi+0xcu)+eax;
            c.push(0x392050u,esi);
            store(c.memory,c.observe,0x392051u,esi,eax);
            store(c.memory,c.observe,0x392053u,esi+4u,ecx);
            c.push(0x392056u,0x39205bu);c.owner(0x392056u,0x393aa3u,4u);
            compare_flags(c.abi,eax,packet);
            if(eax==packet) {
                eax=u32(c.memory,esi);
                store(c.memory,c.observe,0x3920c9u,esi+4u,eax);
                c.push(0x3920ccu,18u);eax=c.pop();done=true;break;
            }
            compare_flags(c.abi,eax,0u);
            if(eax) {c.push(0x3920d0u,4u);eax=c.pop();done=true;break;}
            if(!u32(c.memory,esi+0xe4u) || !u32(c.memory,esi+0xdcu)) {
                store(c.memory,c.observe,0x392077u,esi+0xc8u,payload);
                store(c.memory,c.observe,0x392081u,esi+0x148u,0u);
            }
            break;
        }
        case payload: {
            eax=u32(c.memory,esi+0x148u);
            const auto count=u32(c.memory,esi+0x120u);
            compare_flags(c.abi,eax,count);
            if(eax>=count) {
                store(c.memory,c.observe,0x391fdau,esi+0xc8u,packet);
                break;
            }
            c.push(0x391fe5u,esi);c.push(0x391fe6u,0x391febu);c.owner(0x391fe6u,0x393eabu,4u);
            logic_flags(c.abi,eax,4u);
            if(eax) {
                store(c.memory,c.observe,0x391f5du,esi+0xc8u,next_payload);
                break;
            }
            low16(eax,u16(c.memory,esi+0x126u)-u16(c.memory,esi+0x13au)+u16(c.memory,esi+0x124u));
            const auto packed=u8(c.memory,esi+0x138u);
            compare_flags(c.abi,packed,1u,1u);
            store16(c.memory,c.observe,0x39200fu,esi+0x14cu,eax);
            if(packed==1u) {
                store(c.memory,c.observe,0x39202du,esi+0xc8u,packed_payload);
                store8(c.memory,c.observe,0x392037u,esi+0x141u,1u);
            } else {
                store(c.memory,c.observe,0x392018u,esi+0xc8u,plain_payload);
                store8(c.memory,c.observe,0x392022u,esi+0x141u,0u);
            }
            break;
        }
        case plain_payload:case packed_payload: {
            eax=u8(c.memory,esi+0x128u);
            const auto expected=u16(c.memory,esi+0xbcu);
            compare_flags(c.abi,eax,expected,2u);
            if(eax==expected) {eax=finish_payload(c,active==packed_payload);done=true;}
            else store(c.memory,c.observe,0x391f5du,esi+0xc8u,next_payload);
            break;
        }
        case next_payload:
            store(c.memory,c.observe,0x391f65u,esi+0x148u,u32(c.memory,esi+0x148u)+1u);
            store(c.memory,c.observe,0x391f6bu,esi+0xc8u,payload);
            break;
        default: {
            Flags flags;
            flags.minus(active-5u,3u,4u);flags.increment(active-8u,4u,true);
            c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
            c.push(0x39208cu,17u);eax=c.pop();done=true;
            break;
        }
        }
    }while(!done);
    edi=c.pop();ebp=c.pop();ebx=c.pop();pop_return(c.memory,c.abi);
}

inline void reset_bit_reader(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0u);ecx=0;logic_flags(c.abi,ecx,4u);
    store(c.memory,c.observe,0x396f3bu,eax+0x20u,0u);
    store(c.memory,c.observe,0x396f3eu,eax+0x24u,0u);
    store(c.memory,c.observe,0x396f41u,eax+0x1cu,0u);
    store(c.memory,c.observe,0x396f44u,eax+0x30u,1u);
    pop_return(c.memory,c.abi,4u);
}

inline void reset_codec(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39458fu,esi);esi=u32(c.memory,esp+8u);logic_flags(c.abi,esi,4u);
    if(esi) {
        c.push(0x394598u,edi);edi=u32(c.memory,esi);eax=esi+0x30u;
        c.push(0x39459eu,eax);c.push(0x39459fu,0x3945a4u);c.owner(0x39459fu,0x396f35u,4u);
        store(c.memory,c.observe,0x3945a4u,esi+0x3cu,0u);
        const auto stage=u32(c.memory,edi+0x48u);
        compare_flags(c.abi,stage,5u);
        if(stage==5u)store(c.memory,c.observe,0x3945aeu,edi+0x48u,1u);
        store(c.memory,c.observe,0x3945b5u,edi+4u,0xfffffffeu);
        edi=c.pop();
    }
    eax=0;logic_flags(c.abi,eax,4u);esi=c.pop();pop_return(c.memory,c.abi,4u);
}

template<std::uint32_t Invoke,std::uint32_t Target> void forward_codec_handle(Call &c) {
    auto &eax=c.abi.gp[0];
    eax=argument(c.memory,c.abi,0u);logic_flags(c.abi,eax,4u);
    if(eax) {eax=u32(c.memory,eax);logic_flags(c.abi,eax,4u);}
    if(eax) {
        c.push(Invoke-1u,eax);c.push(Invoke,Invoke+5u);c.owner(Invoke,Target,4u);
    } else eax=0x80070057u;
    pop_return(c.memory,c.abi,4u);
}

inline void advance_codec_handle(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x394287u,ebp);ebp=esp;eax=u32(c.memory,ebp+8u);
    logic_flags(c.abi,eax,4u);
    if(eax) {eax=u32(c.memory,eax);logic_flags(c.abi,eax,4u);}
    if(eax) {
        ecx=ebp+0xau;c.push(0x39429au,ecx);c.push(0x39429bu,eax);
        c.push(0x39429cu,0x3942a1u);c.owner(0x39429cu,0x39479du,8u);
    } else eax=0x80070057u;
    ebp=c.pop();pop_return(c.memory,c.abi,4u);
}

inline void begin_drain(Call &c) {
    store(c.memory,c.observe,0x3926cfu,c.abi.gp[6]+0xc8u,draining);
}

inline bool start_decode(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto pending=u8(c.memory,esi+0x15cu);
    low8(eax,pending);compare_flags(c.abi,pending,1u,1u);
    if(pending==1u) {begin_drain(c);return true;}
    const auto requeue=u8(c.memory,esi+0x15du);
    low8(ecx,requeue);compare_flags(c.abi,requeue,1u,1u);
    if(requeue!=1u && pending!=2u) {
        const auto used=u8(c.memory,esi+0x15eu);
        compare_flags(c.abi,used,0u,1u);
        if(used) {begin_drain(c);return true;}
    }
    if(pending==2u)store8(c.memory,c.observe,0x3926fau,esi+0x15cu,0u);
    else if(requeue==1u)store8(c.memory,c.observe,0x392708u,esi+0x15du,0u);
    c.push(0x39270fu,u32(c.memory,esi+0x158u));
    store8(c.memory,c.observe,0x392715u,esi+0x15eu,1u);
    c.push(0x39271cu,0x392721u);c.owner(0x39271cu,0x394269u,4u);
    compare_flags(c.abi,eax,short_input);
    if(eax==short_input) {
        eax=u32(c.memory,esi+4u);
        const auto last=u32(c.memory,esi+0x24u);
        compare_flags(c.abi,eax,last);
        if(eax>last)eax=6u;
        else {store8(c.memory,c.observe,0x39277eu,esi+0x15cu,2u);eax=0;logic_flags(c.abi,eax,4u);}
        return false;
    }
    if(eax==refill)eax=0;
    logic_flags(c.abi,eax,4u);
    if(std::bit_cast<std::int32_t>(eax)<0) {
        Flags flags;eax=flags.increment(0u,4u,false);
        c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
        return false;
    }
    begin_drain(c);
    return true;
}

inline bool drain_decode(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=esi+0x15cu;
    const auto pending=u8(c.memory,eax);
    compare_flags(c.abi,pending,1u,1u);
    if(pending==1u) {
        store(c.memory,c.observe,0x392661u,esi+0xc8u,ready);
        store8(c.memory,c.observe,0x392667u,eax,0u);
    }
    c.push(0x39266au,u32(c.memory,esi+0x158u));
    c.push(0x392670u,0x392675u);c.owner(0x392670u,0x394287u,4u);
    compare_flags(c.abi,eax,4u);
    if(eax==4u)store8(c.memory,c.observe,0x39267au,esi+0x15du,1u);
    ecx=refill;compare_flags(c.abi,eax,ecx);
    if(eax==refill) {
        eax=0;
        store8(c.memory,c.observe,0x39268cu,esi+0x15du,1u);
        store(c.memory,c.observe,0x392693u,esi+0xc8u,ready);
    }
    compare_flags(c.abi,eax,skip_packet);
    if(eax==skip_packet) {
        c.push(0x3926a4u,u32(c.memory,esi+0x158u));
        c.push(0x3926aau,0x3926afu);c.owner(0x3926aau,0x39424bu,4u);
        store8(c.memory,c.observe,0x3926afu,esi+0x15du,1u);
        store(c.memory,c.observe,0x3926b6u,esi+0xc8u,next_payload);
        return true;
    }
    compare_flags(c.abi,eax,short_input);
    if(eax==short_input) {
        eax=u32(c.memory,esi+4u);
        const auto last=u32(c.memory,esi+0x24u);
        compare_flags(c.abi,eax,last);
        if(eax>last) {eax=6u;return false;}
        store8(c.memory,c.observe,0x392743u,esi+0x15cu,1u);
    } else if(eax) {
        compare_flags(c.abi,eax,5u);
        if(eax==5u) {eax=6u;return false;}
        logic_flags(c.abi,eax,4u);
        if(std::bit_cast<std::int32_t>(eax)<0) {
            c.push(0x392761u,u32(c.memory,esi+0x158u));
            c.push(0x392767u,0x39276cu);c.owner(0x392767u,0x39424bu,4u);
        }
        store(c.memory,c.observe,0x39276cu,esi+0xc8u,ready);
    }
    eax=0;logic_flags(c.abi,eax,4u);
    return false;
}

// 392613 transitions between ASF refill, the first decode of a payload,
// and draining the current codec block. The pending flags belong to the
// native decoder and survive calls to the media object's packet processor.
inline void advance(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x392613u,ebx);c.push(0x392614u,esi);esi=u32(c.memory,esp+0xcu);
    logic_flags(c.abi,esi,4u);c.push(0x39261bu,edi);
    bool available=esi!=0;
    if(available) {
        const auto handle=u32(c.memory,esi+0x158u);
        compare_flags(c.abi,handle,0u);available=handle!=0;
    }
    if(available) {
        c.push(0x39262fu,ready);edi=c.pop();ebx=short_input;
        bool again;
        do {
            const auto state=u32(c.memory,esi+0xc8u);
            Flags flags;
            eax=flags.minus(state,ready,4u);
            if(state!=ready)eax=flags.increment(eax,4u,true);
            c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
            if(state==ready)again=start_decode(c);
            else if(state==draining)again=drain_decode(c);
            else {
                c.push(0x392648u,0x39264du);c.owner(0x392648u,0x391f1au,0u);
                logic_flags(c.abi,eax,4u);again=eax==0;
            }
        }while(again);
    } else {c.push(0x392787u,2u);eax=c.pop();}
    edi=c.pop();esi=c.pop();ebx=c.pop();pop_return(c.memory,c.abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_decode_step

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_decode_step_kernels() {
    using namespace pcm_decode_step;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x391f1au,run<next_input_window>,{0xf9u,0u,0xffu},true},
        {0x392613u,run<advance>,{0xf9u,0u,0xffu},true},
        {0x39424bu,run<forward_codec_handle<0x39425au,0x39458fu>>,{0xf9u,0u,0xffu},true},
        {0x394269u,run<forward_codec_handle<0x394278u,0x3945c3u>>,{0xf9u,0u,0xffu},true},
        {0x394287u,run<advance_codec_handle>,{0xf9u,0u,0xffu},true},
        {0x39458fu,run<reset_codec>,{0xf9u,0u,0xffu},true},
        {0x396f35u,run<reset_bit_reader>,{0xf9u,0u,0xffu},false},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
