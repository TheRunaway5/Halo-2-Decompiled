#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_draw_packet_publication {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using physics_step_detail::r;
using physics_step_detail::w;

template<std::uint32_t Pc>
inline void instruction(WorldState &state) {
    if (state.instruction_cursor || state.services.instruction)
        state.instruction_literal(Pc);
}

inline void copy_word(WorldState &state,std::uint32_t pc) {
    auto &gp = state.gp;
    const auto value = r(state.memory,gp[esi]);
    native_two_bone_solve::store_and_commit(state,pc,gp[edi],value,[&] {
        const auto stride = (state.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        gp[esi] += stride;
        gp[edi] += stride;
        --gp[ecx];
    });
}

template<std::uint32_t Pc>
inline void copy_words(WorldState &state) {
    instruction<Pc>(state);
    while (state.gp[ecx]) {
        copy_word(state,Pc);
        if (state.services.instruction)
            state.services.instruction(Pc);
    }
}

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_PACKET_PUBLICATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;

    auto &gp = state.gp;
    instruction<0x4045d7u>(state);
    w(state.memory,state.observe,0x4045d7u,gp[eax],4,0x200260u);
    instruction<0x4045ddu>(state);
    gp[edi] = gp[eax] + 4u;
    instruction<0x4045e0u>(state);
    gp[ecx] = 8;
    instruction<0x4045e5u>(state);
    gp[esi] = gp[ebp];
    copy_words<0x4045e7u>(state);

    instruction<0x4045e9u>(state);
    w(state.memory,state.observe,0x4045e9u,gp[eax]+0x24u,4,0x800a60u);
    instruction<0x4045f0u>(state);
    gp[esi] = gp[ebp] + 0x28u;
    instruction<0x4045f3u>(state);
    gp[edi] = gp[eax] + 0x28u;
    instruction<0x4045f6u>(state);
    gp[ecx] = 32;
    copy_words<0x4045fbu>(state);

    instruction<0x4045fdu>(state);
    gp[ecx] = r(state.memory,gp[ebp]+0xa8u);
    instruction<0x404603u>(state);
    w(state.memory,state.observe,0x404603u,gp[eax]+0xa8u,4,0x417f8u);
    instruction<0x40460du>(state);
    w(state.memory,state.observe,0x40460du,gp[eax]+0xacu,4,gp[ecx]);
    instruction<0x404613u>(state);
    w(state.memory,state.observe,0x404613u,gp[eax]+0xb0u,4,0x81e20u);
    instruction<0x40461du>(state);
    gp[ecx] = r(state.memory,gp[ebp]+0xacu);
    instruction<0x404623u>(state);
    w(state.memory,state.observe,0x404623u,gp[eax]+0xb4u,4,gp[ecx]);
    instruction<0x404629u>(state);
    gp[edx] = r(state.memory,gp[ebp]+0xb0u);
    instruction<0x40462fu>(state);
    w(state.memory,state.observe,0x40462fu,gp[eax]+0xb8u,4,gp[edx]);
    instruction<0x404635u>(state);
    w(state.memory,state.observe,0x404635u,gp[eax]+0xbcu,4,0x241e40u);
    instruction<0x40463fu>(state);
    gp[esi] = gp[ebp] + 0xb4u;
    instruction<0x404645u>(state);
    gp[edi] = gp[eax] + 0xc0u;
    instruction<0x40464bu>(state);
    gp[ecx] = 9;
    copy_words<0x404650u>(state);

    instruction<0x404652u>(state);
    w(state.memory,state.observe,0x404652u,gp[eax]+0xe4u,4,0x81e74u);
    instruction<0x40465cu>(state);
    gp[ecx] = r(state.memory,gp[ebp]+0xdcu);
    instruction<0x404662u>(state);
    w(state.memory,state.observe,0x404662u,gp[eax]+0xe8u,4,gp[ecx]);
    instruction<0x404668u>(state);
    gp[edx] = r(state.memory,gp[ebp]+0xe0u);
    instruction<0x40466eu>(state);
    w(state.memory,state.observe,0x40466eu,gp[eax]+0xecu,4,gp[edx]);
    instruction<0x404674u>(state);
    gp[ecx] = r(state.memory,gp[ebx]+0x788u);
    instruction<0x40467au>(state);
    state.flags.logic(gp[ecx],4);
    instruction<0x40467cu>(state);
    gp[edi] = state.pop();
    instruction<0x40467du>(state);
    return state.flags.zf ? 0x4046a7u : 0x40467fu;
}
} // namespace halo2::native_lens_draw_packet_publication
