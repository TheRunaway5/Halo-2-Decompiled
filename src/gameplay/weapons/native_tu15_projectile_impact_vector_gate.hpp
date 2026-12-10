#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_impact_vector_gate {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::esp;

constexpr std::uint32_t normalizer_return = 0xfe28cu;
constexpr std::uint32_t vector_response = 0xfe299u;
constexpr std::uint32_t clear_axis = 0xfe4d7u;

template<class Quiet, class At>
std::uint32_t route_after_normalizer(WorldState &state, Quiet quiet, At at) {
    if (!quiet())
        return normalizer_return;
    at(normalizer_return);
    const auto threshold = physics_step_detail::r(state.memory, 0x46a0e8u);
    state.flags.scalar_compare(state.xmm[0], _mm_set_ss(physics_step_detail::f(threshold)), false);
    if (!quiet())
        return 0xfe293u;
    at(0xfe293u);
    return state.flags.cf || state.flags.zf ? clear_axis : vector_response;
}

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_IMPACT_VECTOR_GATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    };
    if (!quiet())
        return 0;
    const auto at = [&](std::uint32_t pc) {
        if (position)
            *position = pc;
    };

    at(0xfe283u);
    state.gp[eax] = state.gp[esp] + 0x70u;
    at(0xfe287u);
    native_two_bone_solve::push_word(state, 0xfe287u, normalizer_return);
    invoke();
    return route_after_normalizer(state, quiet, at);
}
} // namespace halo2::native_projectile_impact_vector_gate
