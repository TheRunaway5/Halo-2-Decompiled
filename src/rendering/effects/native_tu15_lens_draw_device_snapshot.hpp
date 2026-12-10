#pragma once

#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"

namespace halo2::native_lens_draw_device_snapshot {
using native_lens_draw_packet_publication::WorldState;
using native_lens_draw_packet_publication::instruction;
using native_lens_draw_packet_publication::copy_words;
using native_lens_draw_packet_publication::ebp;
using native_lens_draw_packet_publication::ebx;
using native_lens_draw_packet_publication::ecx;
using native_lens_draw_packet_publication::edi;
using native_lens_draw_packet_publication::edx;
using native_lens_draw_packet_publication::esi;
using native_lens_draw_packet_publication::r;
using native_lens_draw_packet_publication::w;

inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_DEVICE_SNAPSHOT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &gp = state.gp;
    instruction<0x4045a7u>(state);
    state.flags.logic(r(state.memory,gp[ebx]+8u,1) & 0x10u,1);
    instruction<0x4045abu>(state);
    native_two_bone_solve::push_word(state,0x4045abu,gp[edi]);
    instruction<0x4045acu>(state);
    if (!state.flags.zf)
        return true;

    instruction<0x4045aeu>(state);
    gp[ecx] = 57;
    instruction<0x4045b3u>(state);
    gp[esi] = gp[ebp];
    instruction<0x4045b5u>(state);
    gp[edi] = 0x411578u;
    copy_words<0x4045bau>(state);
    instruction<0x4045bcu>(state);
    gp[edx] = r(state.memory,gp[ebp]+0xd8u);
    instruction<0x4045c2u>(state);
    w(state.memory,state.observe,0x4045c2u,0x411798u,4,gp[edx]);
    return true;
}
} // namespace halo2::native_lens_draw_device_snapshot
