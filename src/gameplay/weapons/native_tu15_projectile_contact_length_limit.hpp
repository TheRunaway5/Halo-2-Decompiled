#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_length_limit {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t next_motion = 0xfe6c5u;

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_LENGTH_LIMIT");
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
    const auto scalar = [&](std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state.memory, address)));
    };

    auto &gp = state.gp;
    at(0xfe6a3u);
    state.xmm[0] = scalar(gp[ebp] + 0x168u);
    if (!quiet())
        return 0xfe6abu;
    at(0xfe6abu);
    state.flags.scalar_compare(state.xmm[0], scalar(gp[ebp] + 0x170u), false);
    if (!quiet())
        return 0xfe6b2u;
    at(0xfe6b2u);
    if (state.flags.cf)
        return next_motion;
    at(0xfe6b4u);
    gp[eax] = physics_step_detail::r(state.memory, gp[esp] + 0x12cu);
    if (!quiet())
        return 0xfe6bbu;
    at(0xfe6bbu);
    gp[ecx] = 2u;
    at(0xfe6c0u);
    native_two_bone_solve::push_word(state, 0xfe6c0u, next_motion);
    invoke();
    return next_motion;
}
} // namespace halo2::native_projectile_contact_length_limit
