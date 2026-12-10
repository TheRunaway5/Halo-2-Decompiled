#pragma once

#include "campaign/native_campaign_map_live_source_retirement_tu15.hpp"
#include "campaign/native_campaign_map_sound_pool_reset_tu15.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapActiveAudioRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu,sources=0x4f2c4cu,controllers=0x52d668u,
                          events=0x52d670u,driver=0x52d674u;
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

    bool next_event() {
        g[eax]=flags.increment(g[eax],4,false);
        if(flags.sf)return false;
        g[esi]=read(g[ebx]+0x38u);flags.minus(g[eax],g[esi],4);
        if(flags.sf==flags.of)return false;
        g[edx]=read(g[ebx]+0x48u);
        do {
            g[ecx]=flags.logic(g[eax]&31u,4);g[edi]=flags.shift(1u,g[ecx],4);
            g[ecx]=flags.right(g[eax],5u,4,true);
            if(flags.logic(read(g[edx]+g[ecx]*4u)&g[edi],4))return true;
            g[eax]=flags.increment(g[eax],4,false);flags.minus(g[eax],g[esi],4);
        } while(flags.sf!=flags.of);
        return false;
    }

    void retire_controller_link() {
        g[edx]=read(controllers);g[eax]=read(g[edx]+0x44u);
        g[ecx]=flags.product(flags.logic(g[edi]&0xffffu,4),0x1cu);
        g[ecx]=flags.plus(g[ecx],g[eax],4);
        const auto old=read(g[ecx]+2u,1);low_byte(eax,old);
        const auto updated=(old&0x80u)|((old-1u)&0x7fu);low_byte(edx,updated);
        flags.logic(updated&0x7fu,1);store(0x223f7fu,g[ecx]+2u,updated,1);
        if(flags.zf) {
            g[edx]=read(controllers);g[eax]=g[edi];push(0x223f8cu,0x223f91u);
            native_datum_delete_detail::run_source_abi(s);
        }
        store(0x223f91u,g[ebp]+8u,none);
    }

    // 223EE0 drains the initialized 16-entry sound-event array.
    void retire_events() {
        g[esp]=flags.minus(g[esp],0x10u,4);push(0x223ee3u,g[ebx]);g[ebx]=read(events);
        push(0x223eeau,g[ebp]);push(0x223eebu,g[esi]);push(0x223eecu,g[edi]);g[eax]=flags.logic(none,4);
        while(next_event()) {
            flags.minus(g[eax],none,4);
            g[ecx]=read(g[ebx]+0x24u);g[ebp]=read(g[ebx]+0x44u);g[ecx]=flags.product(g[ecx],g[eax]);
            const auto salt=std::bit_cast<std::int16_t>(std::uint16_t(read(g[ecx]+g[ebp],2)));
            g[ecx]=flags.plus(g[ecx],g[ebp],4);
            g[esi]=flags.logic(flags.shift(Word(std::int32_t(salt)),16u,4)|g[eax],4);
            store(0x223f3cu,g[esp]+0x1cu,g[eax],4);
            g[edx]=flags.logic(g[esi]&0xffffu,4)*5u;g[eax]=g[ebp];
            g[edi]=read(g[eax]+g[edx]*4u+8u);flags.minus(g[edi],none,4);g[ebp]=g[eax]+g[edx]*4u;
            if(!flags.zf)retire_controller_link();
            g[eax]=g[esi];g[edx]=g[ebx];push(0x223f9cu,0x223fa1u);
            native_datum_delete_detail::run_source_abi(s);
            g[eax]=read(g[esp]+0x1cu);
        }
        g[edi]=s.pop();g[esi]=s.pop();g[ebp]=s.pop();g[ebx]=s.pop();
        g[esp]=flags.plus(g[esp],0x10u,4);s.pop();
    }

    void stop_empty_voice_table() {
        g[esp]=flags.minus(g[esp],0xcu,4);g[eax]=read(driver);push(0x225ca8u,g[edi]);
        g[edi]=flags.logic(0,4);flags.minus(read(g[eax]+4u,2),g[edi],2);
        store(0x225cafu,g[esp]+4u,g[edi],4);
        g[edi]=s.pop();g[esp]=flags.plus(g[esp],0xcu,4);s.pop();
    }

public:
    explicit MapActiveAudioRetirement(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool admitted() {
        const auto pool=read(events);
        if(!pool || read(pool+0x20u)!=16u || read(pool+0x24u)!=0x14u)return false;
        const auto source=read(sources),device=read(driver);
        if(!source || !device || !supports_map_sound_source_retirement(s.memory,source,MapSoundSourcePhase::ActiveShutdown) ||
           std::bit_cast<std::int16_t>(std::uint16_t(read(device+4u,2)))>0)
            return false;
        const auto limit=read(pool+0x38u);
        if(limit>16u)return false;
        const auto controller=read(controllers);
        if(controller)return matches_map_sound_pool(s.memory,controller,false);
        if(!limit)return true;
        const auto occupied=read(read(pool+0x48u)),rows=read(pool+0x44u);
        for(unsigned i=0;i<limit;++i)
            if((occupied&(1u<<i)) && read(rows+i*0x14u+8u)!=none)return false;
        return true;
    }

    void run() {
        push(0x129012u,g[ebp]);push(0x129013u,0x129018u);retire_events();
        MapLiveSourceRetirement(s).run();
        low_byte(eax,read(g[esp]+0x10u,1));flags.logic(g[eax]&0xffu,1);g[ebp]=s.pop();
        push(0x12911eu,0x129123u);stop_empty_voice_table();
        low_byte(ebx,read(g[esp]+0xcu,1));
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15
