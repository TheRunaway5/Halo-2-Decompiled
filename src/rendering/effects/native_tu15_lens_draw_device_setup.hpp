#pragma once

#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"

namespace halo2::native_lens_draw_device_setup {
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

constexpr std::uint32_t device_flags = 0x411570u;

inline void mark_shader_change(WorldState &state) {
    const auto value = r(state.memory,device_flags) | 0x2000u;
    native_two_bone_solve::store_and_commit(state,0x404549u,device_flags,value,[&] {
        state.flags.logic(value,4);
    });
}

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_DEVICE_SETUP");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;

    auto &gp = state.gp;
    instruction<0x404532u>(state);
    gp[edx] = r(state.memory,gp[eax]+8u);
    instruction<0x404535u>(state);
    gp[ecx] = r(state.memory,gp[edx]+0x24u);
    instruction<0x404538u>(state);
    native_two_bone_solve::push_word(state,0x404538u,gp[ebp]);
    instruction<0x404539u>(state);
    native_two_bone_solve::push_word(state,0x404539u,gp[esi]);
    instruction<0x40453au>(state);
    gp[ecx] = state.flags.logic(gp[ecx] | r(state.memory,gp[edx]+0x20u),4);
    instruction<0x40453du>(state);
    if (state.flags.zf) {
        instruction<0x40453fu>(state);
        gp[edx] = r(state.memory,gp[ebx]+0x788u);
        instruction<0x404545u>(state);
        state.flags.logic(gp[edx],4);
        instruction<0x404547u>(state);
        if (!state.flags.zf) {
            instruction<0x404549u>(state);
            mark_shader_change(state);
        }
    }

    instruction<0x404553u>(state);
    w(state.memory,state.observe,0x404553u,gp[ebx]+0x788u,4,gp[ecx]);
    instruction<0x404559u>(state);
    gp[edx] = r(state.memory,gp[eax]+8u);
    instruction<0x40455cu>(state);
    gp[ecx] = r(state.memory,gp[edx]+0xecu);
    instruction<0x404562u>(state);
    gp[ecx] = state.flags.logic(gp[ecx] & 0x100u,4);
    instruction<0x404568u>(state);
    w(state.memory,state.observe,0x404568u,gp[ebx]+0x78cu,4,gp[ecx]);
    instruction<0x40456eu>(state);
    gp[ebp] = r(state.memory,gp[eax]+8u);
    instruction<0x404571u>(state);
    gp[edx] = r(state.memory,gp[ebp]+0xd8u);
    instruction<0x404577u>(state);
    gp[eax] = r(state.memory,gp[ebx]);
    instruction<0x404579u>(state);
    gp[ecx] = r(state.memory,gp[ebx]+4u);
    instruction<0x40457cu>(state);
    w(state.memory,state.observe,0x40457cu,gp[ebx]+0x790u,4,gp[edx]);
    instruction<0x404582u>(state);
    gp[edx] = r(state.memory,device_flags);
    instruction<0x404588u>(state);
    gp[edx] = state.flags.logic(gp[edx] | 0x4000u,4);
    instruction<0x40458eu>(state);
    state.flags.minus(gp[eax],gp[ecx],4);
    instruction<0x404590u>(state);
    w(state.memory,state.observe,0x404590u,device_flags,4,gp[edx]);
    instruction<0x404596u>(state);
    return state.flags.cf ? 0x4045a7u : 0x404598u;
}
} // namespace halo2::native_lens_draw_device_setup
