#pragma once

#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"

namespace halo2::native_lens_draw_packet_return {
using native_lens_draw_packet_publication::WorldState;
using native_lens_draw_packet_publication::instruction;
using native_lens_draw_packet_publication::eax;
using native_lens_draw_packet_publication::ebp;
using native_lens_draw_packet_publication::ebx;
using native_lens_draw_packet_publication::ecx;
using native_lens_draw_packet_publication::edx;
using native_lens_draw_packet_publication::esi;
using native_lens_draw_packet_publication::r;
using native_lens_draw_packet_publication::w;

inline bool reference_mode() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_PACKET_RETURN");
        return value && *value;
    }();
    return reference;
}

template<bool Extended>
inline bool run(WorldState &state) {
    if (reference_mode() || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &gp = state.gp;
    if constexpr (Extended) {
        instruction<0x40467fu>(state);
        w(state.memory,state.observe,0x40467fu,gp[eax]+0xf0u,4,0x80288u);
        instruction<0x404689u>(state);
        gp[ecx] = r(state.memory,gp[ebp]+0x20u);
        instruction<0x40468cu>(state);
        w(state.memory,state.observe,0x40468cu,gp[eax]+0xf4u,4,gp[ecx]);
        instruction<0x404692u>(state);
        gp[edx] = r(state.memory,gp[ebp]+0x24u);
        instruction<0x404695u>(state);
        w(state.memory,state.observe,0x404695u,gp[eax]+0xf8u,4,gp[edx]);
    }

    instruction<Extended ? 0x40469bu : 0x4046a7u>(state);
    gp[esi] = state.pop();
    instruction<Extended ? 0x40469cu : 0x4046a8u>(state);
    gp[eax] = state.flags.plus(gp[eax],Extended ? 0xfcu : 0xf0u,4);
    instruction<Extended ? 0x4046a1u : 0x4046adu>(state);
    gp[ebp] = state.pop();
    constexpr auto publish = Extended ? 0x4046a2u : 0x4046aeu;
    instruction<publish>(state);
    w(state.memory,state.observe,publish,gp[ebx],4,gp[eax]);
    instruction<Extended ? 0x4046a4u : 0x4046b0u>(state);
    gp[ebx] = state.pop();
    instruction<Extended ? 0x4046a5u : 0x4046b1u>(state);
    gp[ecx] = state.pop();
    instruction<Extended ? 0x4046a6u : 0x4046b2u>(state);
    state.pop();
    return true;
}
} // namespace halo2::native_lens_draw_packet_return
