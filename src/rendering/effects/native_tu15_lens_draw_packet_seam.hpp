#pragma once

#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"

namespace halo2::native_lens_draw_packet_seam {
using native_lens_draw_packet_publication::instruction;
using native_lens_draw_packet_publication::ebx;
using native_lens_draw_packet_publication::ecx;
using native_lens_draw_packet_publication::edx;
using native_world_leaves_detail::esp;
using native_lens_draw_packet_publication::r;

template<class State,class Child>
inline bool run(State &state,Child child) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_PACKET_SEAM");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &gp = state.gp;
    instruction<0x4045c8u>(state);
    gp[ecx] = r(state.memory,gp[esp]+0x10u);
    instruction<0x4045ccu>(state);
    state.flags.logic(gp[ecx],4);
    instruction<0x4045ceu>(state);
    if (!state.flags.zf)
        return true;

    instruction<0x4045d0u>(state);
    gp[edx] = gp[ebx];
    instruction<0x4045d2u>(state);
    native_two_bone_solve::push_word(state,0x4045d2u,0x4045d7u);
    child(state);
    return true;
}
} // namespace halo2::native_lens_draw_packet_seam
