#pragma once

#include "campaign/native_campaign_map_live_source_retirement_tu15.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

inline bool supports_timed_map_sound_clock(const SourcePhysicsContactMemory &memory) {
    using physics_step_detail::r;
    const auto pool=r(memory,0x4f2c4cu,4);
    if(!pool || !supports_map_sound_source_retirement(memory,pool,MapSoundSourcePhase::TimedFade))return false;
    const auto game=r(memory,0x4f3218u,4);
    return !game || !r(memory,game+0x1120u,1);
}

template<class State> class MapTimedSoundClock {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word sources=0x4f2c4cu,sound=0x4f2c50u,game=0x4f3218u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}
    void low_byte(Register reg,Word value) {g[reg]=(g[reg]&0xffffff00u)|value;}

    void read_clock(Word site,Word continuation) {
        push(site,continuation);
        g[eax]=read(0x41b774u);
        s.instruction_literal(0x33b595u);
        g[eax]=read(g[eax]);
        s.pop();
    }

    bool next_source(Word site,Word continuation) {
        g[ecx]=g[ebp];push(site,continuation);
        auto eflags=s.other_flags|flags.bits();
        native_effect_slot_scan_detail::run(s.memory,g,eflags,s.observe);
        s.other_flags=eflags&~0x8d5u;flags.load(eflags);
        g[ecx]=g[eax];flags.minus(g[ecx],g[ebx],4);g[eax]=g[ebx];
        if(!flags.zf) {
            g[eax]=read(g[ebp]+0x24u);g[edx]=read(g[ebp]+0x44u);
            g[eax]=flags.product(g[eax],g[ecx]);
            const auto salt=std::bit_cast<std::int16_t>(std::uint16_t(read(g[eax]+g[edx],2)));
            g[eax]=flags.logic(flags.shift(Word(std::int32_t(salt)),16u,4)|g[ecx],4);
        }
        flags.minus(g[eax],g[ebx],4);
        return !flags.zf;
    }

    // The inactive 12D320 branch returns before inspecting fade timing.
    void sample_inactive_fade() {
        g[esp]=flags.minus(g[esp],0xcu,4);push(0x12d323u,g[ebp]);push(0x12d324u,g[esi]);
        g[esi]=g[eax];g[eax]=read(sources);
        g[esi]=flags.product(flags.logic(g[esi]&0xffffu,4),0xbcu);
        push(0x12d338u,g[edi]);g[edi]=read(g[eax]+0x44u);
        low_byte(ecx,read(g[esi]+g[edi]+4u,1));g[esi]=flags.plus(g[esi],g[edi],4);
        low_byte(ecx,flags.right(g[ecx]&0xffu,7u,1,false));g[ebp]=flags.logic(0,4);
        flags.logic(g[ecx]&1u,1);g[edi]=s.pop();g[esi]=s.pop();g[eax]=g[ebp];
        g[ebp]=s.pop();g[esp]=flags.plus(g[esp],0xcu,4);s.pop();
    }

    // 13A7E6 has already closed map activity, so 128870 observes the live
    // clock and inactive game descriptor before returning at 1288FE.
    void poll_closed_map() {
        g[eax]=read(sound);push(0x128875u,g[esi]);g[esi]=read(g[eax]+0x80u);
        read_clock(0x12887cu,0x128881u);
        g[ecx]=read(game);g[eax]=flags.minus(g[eax],g[esi],4);
        if(flags.logic(g[ecx],4)) {
            low_byte(edx,read(g[ecx]+0x1120u,1));flags.logic(g[edx]&0xffu,1);
        }
        g[esi]=s.pop();s.pop();
    }

    void await_clock_deadline() {
        using namespace physics_step_detail;
        s.xmm[0]=_mm_cvtsi32_ss(s.xmm[0],si(read(g[esp]+0x10u)));
        s.xmm[0]=_mm_add_ss(s.xmm[0],_mm_set_ss(f(read(0x46a990u))));
        store(0x1283a8u,g[esp]+0x10u,u(_mm_cvtss_f32(s.xmm[0])));
        g[edi]=s.pop();
        do {
            read_clock(0x1283b0u,0x1283b5u);flags.logic(g[eax],4);
            store(0x1283b7u,g[esp]+0x10u,g[eax]);
            s.require_x87();
            s.fp.push(static_cast<long double>(si(g[eax])));
            if(si(g[eax])<0)s.fp.st(0)=add(s.fp.st(0),ext(f(read(0x46a0c8u))));
            s.fp.push(ext(f(read(g[esp]+0xcu))));
            s.compare_and_pop(s.fp.st(1));
            s.fp.pop();s.fp.status&=~0x200u;
            if(flags.cf || flags.zf)break;
            push(0x1283d1u,0x1283d6u);poll_closed_map();
        } while(true);
    }

public:
    explicit MapTimedSoundClock(State &state):s(state),g(state.gp),flags(state.flags) {}
    void run() {
        push(0x1282f9u,g[ebp]);read_clock(0x1282fau,0x1282ffu);
        g[ebp]=read(sources);g[edx]=flags.logic(0,4);
        store(0x128309u,g[esp]+0xcu,g[eax]);
        if(next_source(0x12830du,0x128312u)) {
            push(0x128334u,g[edi]);
            do {
                g[ecx]=read(g[ebp]+0x44u);g[edi]=flags.logic(g[eax]&0xffffu,4);
                g[esi]=flags.plus(flags.product(g[edi],0xbcu),g[ecx],4);
                push(0x12834au,0x12834fu);sample_inactive_fade();
                store(0x12834fu,g[esi]+0xb0u,g[eax]);store(0x128355u,g[esi]+0xaeu,0,2);
                store(0x12835eu,g[esi]+0xb4u,0x12cu);store(0x128368u,g[esi]+0xb8u,g[ebx]);
                store(0x12836eu,g[esi]+4u,flags.logic(read(g[esi]+4u,1)|0x80u,1),1);
                g[edx]=g[edi]+1u;
            } while(next_source(0x128377u,0x12837cu));
            await_clock_deadline();
        }
        g[ebp]=s.pop();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15
