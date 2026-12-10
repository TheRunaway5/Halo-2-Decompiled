#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include <cstdlib>

namespace halo2::native_e82a0_result_publication {
using physics_world_runtime_detail::WorldState;
using native_tu15_weapon_reload::Frame;
using native_tu15_leaves::ordered_difference_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::scalar;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using physics_step_detail::f;

inline bool enabled(const WorldState& state) {
    static const bool reference = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_RESULT_PUBLICATION");
        return value && *value;
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx
        && (_mm_getcsr() & 0x1f80u) == 0x1f80u;
}

inline std::uint32_t low_word(__m128 value) {
    return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}

enum class Exit { returned, orientation_ready };

template<class State, class Orientation>
Exit run(State& state, Orientation&& orientation) {
    Frame frame{state};
    auto& gp = frame.gp;
    auto& xmm = state.xmm;
    const auto& stack = gp[esp];

    gp[esi] = frame.read(0xe8787u, stack + 0xe4u);
    frame.at(0xe878eu);
    frame.flags.scalar_compare(xmm[0], xmm[5], true);
    frame.at(0xe8791u);
    state.set(eax, frame.flags.bits() | 2u, 1, 8);
    frame.at(0xe8792u);
    frame.flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
    frame.store(0xe8795u, gp[esi] + 8u, 4, low_word(xmm[0]));
    frame.at(0xe879au);
    if (!frame.flags.pf) {
        xmm[0] = scalar(f(frame.read(0xe879cu, 0x46a2ecu)));
        frame.pop(0xe87a4u, edi);
        frame.store(0xe87a5u, gp[esi] + 4u, 4, low_word(xmm[5]));
        frame.store(0xe87aau, gp[esi], 4, low_word(xmm[0]));
        frame.pop(0xe87aeu, esi);
        frame.pop(0xe87afu, ebp);
        frame.pop(0xe87b0u, ebx);
        frame.at(0xe87b1u);
        gp[esp] = frame.flags.plus(stack, 0xc8u, 4);
        frame.finish(0xe87b7u, 12u);
        return Exit::returned;
    }

    xmm[2] = ordered_add_ss(xmm[2], scalar(f(frame.read(0xe87bau, stack + 0x54u))));
    frame.at(0xe87c0u);
    xmm[0] = ordered_difference_ss(xmm[0], xmm[2]);
    frame.at(0xe87c4u);
    frame.flags.scalar_compare(xmm[5], xmm[0], false);
    frame.store(0xe87c7u, gp[esi] + 8u, 4, low_word(xmm[0]));
    frame.at(0xe87ccu);
    if (!frame.flags.cf && !frame.flags.zf) {
        frame.at(0xe87ceu);
        xmm[0] = xmm[5];
    }
    gp[eax] = frame.read(0xe87d1u, stack + 0xe0u);
    frame.store(0xe87d8u, gp[esi] + 8u, 4, low_word(xmm[0]));

    // Preserve the source reads and frame writes even when their vectors overlap.
    gp[edx] = frame.read(0xe87ddu, gp[eax]);
    gp[ecx] = frame.read(0xe87dfu, gp[eax] + 4u);
    frame.store(0xe87e2u, stack + 0x58u, 4, gp[edx]);
    gp[edx] = frame.read(0xe87e6u, gp[eax] + 8u);
    frame.store(0xe87e9u, stack + 0x5cu, 4, gp[ecx]);
    frame.store(0xe87edu, stack + 0x60u, 4, gp[edx]);
    frame.at(0xe87f1u);
    gp[edx] = stack + 0x70u;
    frame.at(0xe87f5u);
    gp[ecx] = stack + 0x58u;
    frame.child(0xe87f9u, 0xe87feu, orientation);
    return Exit::orientation_ready;
}
} // namespace halo2::native_e82a0_result_publication
