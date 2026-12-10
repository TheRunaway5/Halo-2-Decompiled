#pragma once

#include "rendering/effects/native_tu15_lens_draw_device_growth.hpp"

namespace halo2::native_lens_draw_zero_state {
using native_lens_draw_packet_publication::instruction;
using native_lens_draw_packet_publication::eax;
using native_lens_draw_packet_publication::ebx;
using native_lens_draw_packet_publication::ecx;
using native_lens_draw_packet_publication::edx;
using native_lens_draw_packet_publication::r;
using native_lens_draw_packet_publication::w;
using native_lens_draw_device_growth::half;
using native_two_bone_solve::push_word;

template<class State,class Service,class Allocate>
inline bool run(State &state,Service service,Allocate allocate) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_ZERO_STATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &gp = state.gp;
    instruction<0x4044ccu>(state);
    gp[ecx] = r(state.memory,0x411570u);
    instruction<0x4044d2u>(state);
    gp[eax] = r(state.memory,gp[ebx]+0x788u);
    instruction<0x4044d8u>(state);
    gp[ecx] = state.flags.logic(gp[ecx] | 0x4800u,4);
    instruction<0x4044deu>(state);
    state.flags.logic(gp[eax],4);
    instruction<0x4044e0u>(state);
    w(state.memory,state.observe,0x4044e0u,0x411570u,4,gp[ecx]);
    instruction<0x4044e6u>(state);
    if (!state.flags.zf) {
        instruction<0x4044e8u>(state);
        gp[eax] = gp[ecx];
        instruction<0x4044eau>(state);
        gp[eax] = state.flags.logic(gp[eax] | 0x2000u,4);
        instruction<0x4044efu>(state);
        w(state.memory,state.observe,0x4044efu,0x411570u,4,gp[eax]);
    }

    instruction<0x4044f4u>(state);
    gp[edx] = r(state.memory,0x4117c8u);
    instruction<0x4044fau>(state);
    push_word(state,0x4044fau,gp[edx]);
    instruction<0x4044fbu>(state);
    push_word(state,0x4044fbu,0x404500u);
    service(state,0x3ff7a0u,0x4044fbu);

    instruction<0x404500u>(state);
    gp[eax] = r(state.memory,gp[ebx]);
    instruction<0x404502u>(state);
    state.flags.minus(gp[eax],r(state.memory,gp[ebx]+4u),4);
    instruction<0x404505u>(state);
    if (!state.flags.cf) {
        instruction<0x404507u>(state);
        gp[eax] = r(state.memory,0x412728u);
        instruction<0x40450cu>(state);
        gp[ecx] = gp[eax];
        instruction<0x40450eu>(state);
        gp[ecx] = half(state,gp[ecx]);
        instruction<0x404510u>(state);
        push_word(state,0x404510u,gp[ecx]);
        instruction<0x404511u>(state);
        push_word(state,0x404511u,0x404516u);
        service(state,0x404bc0u,0x404511u);
    }

    instruction<0x404516u>(state);
    gp[edx] = gp[ebx];
    instruction<0x404518u>(state);
    push_word(state,0x404518u,0x40451du);
    allocate(state);

    instruction<0x40451du>(state);
    w(state.memory,state.observe,0x40451du,gp[eax],4,0x41e78u);
    instruction<0x404523u>(state);
    w(state.memory,state.observe,0x404523u,gp[eax]+4u,4,0x210000u);
    instruction<0x40452au>(state);
    gp[eax] = state.flags.plus(gp[eax],8,4);
    instruction<0x40452du>(state);
    w(state.memory,state.observe,0x40452du,gp[ebx],4,gp[eax]);
    instruction<0x40452fu>(state);
    gp[ebx] = state.pop();
    instruction<0x404530u>(state);
    gp[ecx] = state.pop();
    instruction<0x404531u>(state);
    state.pop();
    return true;
}
} // namespace halo2::native_lens_draw_zero_state
