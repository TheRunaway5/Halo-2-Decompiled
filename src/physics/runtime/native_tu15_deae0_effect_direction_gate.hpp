#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_direction_gate {
using physics_world_runtime_detail::WorldState;

template<class Normalize>
std::uint32_t run(WorldState &state, Normalize normalize) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_DIRECTION_GATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;

    state.instruction_literal(0xdf220u);
    native_two_bone_solve::push_word(state, 0xdf220u, 0xdf225u);
    normalize();
    state.instruction_literal(0xdf225u);
    const auto zero = physics_step_detail::r(state.memory, 0x46a0e8u, 4);
    state.flags.scalar_compare(state.xmm[0], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(zero))), false);
    state.instruction_literal(0xdf22cu);
    return state.flags.cf || state.flags.zf ? 0xdf42du : 0xdf232u;
}
} // namespace halo2::native_deae0_effect_direction_gate
