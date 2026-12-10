#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1ce080_fp_mask {
using native_tu15_combat_action_1864e0_contact_query::at;
using native_tu15_combat_action_1864e0_contact_query::eax;
using native_tu15_combat_action_1864e0_contact_query::ecx;
using native_tu15_combat_action_1864e0_contact_query::esp;
using native_two_bone_solve::push_word;
using physics_step_detail::r;
using physics_step_detail::w;

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1CE080_FP_MASK");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State, class Dispatch>
void mask_exceptions(State &state, Dispatch dispatch) {
    auto &g = state.gp;
    at(state, 0x1ce080u);
    push_word(state, 0x1ce080u, g[ecx]);
    at(state, 0x1ce081u);
    push_word(state, 0x1ce081u, 0x8001fu);
    at(state, 0x1ce086u);
    push_word(state, 0x1ce086u, 0x9001fu);
    at(state, 0x1ce08bu);
    push_word(state, 0x1ce08bu, 0x1ce090u);
    dispatch(state, 0x32b3d6u, 0x1ce08bu, false);

    // The original stores MXCSR over the reserved stack slot before
    // merging the exception masks, then reloads through that same slot.
    at(state, 0x1ce090u);
    w(state.memory, state.observe, 0x1ce090u, g[esp] + 8u, 4, _mm_getcsr());
    at(state, 0x1ce095u);
    g[eax] = r(state.memory, g[esp] + 8u, 4);
    at(state, 0x1ce099u);
    g[eax] = state.flags.logic(g[eax] | 0x1f80u, 4);
    at(state, 0x1ce09eu);
    w(state.memory, state.observe, 0x1ce09eu, g[esp] + 8u, 4, g[eax]);
    at(state, 0x1ce0a2u);
    _mm_setcsr(r(state.memory, g[esp] + 8u, 4));
    at(state, 0x1ce0a7u);
    g[esp] = state.flags.plus(g[esp], 12u, 4);
    at(state, 0x1ce0aau);
    state.pop();
}

} // namespace halo2::native_tu15_combat_action_1ce080_fp_mask
