#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_distance_call {
using physics_world_runtime_detail::WorldState;

template<class Dispatch>
bool run(WorldState &state, Dispatch dispatch) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_DISTANCE_CALL");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    state.instruction_literal(0xdf07fu);
    native_two_bone_solve::push_word(state, 0xdf07fu, 0xdf084u);
    dispatch(0xe82a0u, 0xdf07fu, false);
    return true;
}
} // namespace halo2::native_deae0_effect_distance_call
