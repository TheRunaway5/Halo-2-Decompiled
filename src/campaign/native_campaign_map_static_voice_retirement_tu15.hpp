#pragma once

#include "audio/native_tu15_sound_source_stop.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

inline bool supports_map_shared_voice_retirement(const SourcePhysicsContactMemory &memory,std::uint32_t datum) {
    using physics_step_detail::r;
    if(datum==0xffffffffu)return true;
    const auto pool=r(memory,0x50ebecu,4),index=datum&0xffffu;
    if(!pool || r(memory,pool+0x20u,4)!=51u || r(memory,pool+0x24u,4)!=0x6cu ||
       index>=51u || index>=r(memory,pool+0x38u,4))return false;
    const auto rows=r(memory,pool+0x44u,4),bitmap=r(memory,pool+0x48u,4),voice=rows+index*0x6cu;
    if(!rows || !bitmap || !(r(memory,bitmap+(index>>5u)*4u,4)&(1u<<(index&31u))) ||
       r(memory,voice,2)!=(datum>>16u) || !r(memory,voice+0xau,2))return false;
    const auto channel=r(memory,voice+2u,2);
    return channel==0xffffu || channel<64u;
}

inline bool supports_map_static_voice_retirement(const SourcePhysicsContactMemory &memory,
                                                std::uint32_t index,std::uint32_t source) {
    using physics_step_detail::r;
    const auto sound=r(memory,0x4f2c50u,4);
    if(!sound)return false;
    const auto count=r(memory,sound+0x208u,2);
    if(count>0x80u || index>=count)return false;
    const auto voices=r(memory,0x4f2c48u,4);
    if(!voices)return false;
    const auto voice=voices+index*0x24u;
    return r(memory,voice,4)==source && r(memory,voice+0xcu,2)==0xffffu &&
           supports_map_shared_voice_retirement(memory,r(memory,voice+4u,4));
}

// Static-slot release may drop a shared voice after clearing its cache pins.
// Both native owners use the original call frame and the real datum free.
template<class State> void retire_map_static_voice(State &state) {
    auto abi=state.save();
    SourcePhysicsContactRuntimeServices services;
    services.required_owner=[&](auto &memory,const auto &site,auto &child,const auto &observe) {
        if(site.instruction==0x12d1b2u && site.target==0x224a60u && !site.tail) {
            native_tu15_sound::source_eligibility::Call voice{memory,child,observe,services};
            native_tu15_sound::source_stop::release_shared_voice(voice);
        } else if(site.instruction==0x224ab6u && site.target==0x16e8a0u && site.tail) {
            state.load(child);
            native_datum_delete_detail::run_source_abi(state);
            child=state.save();
        } else throw std::runtime_error("Unadmitted campaign map sound voice owner");
    };
    native_tu15_sound::source_eligibility::Call voice{state.memory,abi,state.observe,services};
    native_tu15_sound::source_stop::release_static_voice(voice);
    state.load(abi);
}

} // namespace halo2::native_campaign_map_retirement_tu15
