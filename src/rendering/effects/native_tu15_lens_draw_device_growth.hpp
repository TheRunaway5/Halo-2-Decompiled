#pragma once

#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"
#include "rendering/native_tu15_model_hierarchy.hpp"

namespace halo2::native_lens_draw_device_growth {
using native_lens_draw_packet_publication::instruction;
using native_lens_draw_packet_publication::eax;
using native_lens_draw_packet_publication::ecx;
using native_lens_draw_packet_publication::r;

template<class State>
inline std::uint32_t half(State &state,std::uint32_t value) {
#if defined(__x86_64__) && !defined(_MSC_VER)
    const auto shifted = native_model_hierarchy_detail::shift_right1(value,state.flags.bits());
    state.flags.load(shifted.flags);
    return shifted.value;
#else
    return state.flags.right(value,1u,4,false);
#endif
}

template<class State,class Grow>
inline bool run(State &state,Grow grow) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_DEVICE_GROWTH");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &gp = state.gp;
    instruction<0x404598u>(state);
    gp[eax] = r(state.memory,0x412728u);
    instruction<0x40459du>(state);
    gp[ecx] = gp[eax];
    instruction<0x40459fu>(state);
    gp[ecx] = half(state,gp[ecx]);
    instruction<0x4045a1u>(state);
    native_two_bone_solve::push_word(state,0x4045a1u,gp[ecx]);
    instruction<0x4045a2u>(state);
    native_two_bone_solve::push_word(state,0x4045a2u,0x4045a7u);
    grow(state);
    return true;
}
} // namespace halo2::native_lens_draw_device_growth
