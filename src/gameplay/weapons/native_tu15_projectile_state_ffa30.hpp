#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include <cstdlib>

namespace halo2::native_projectile_state_ffa30 {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;

constexpr std::uint32_t complete = 0xffffffffu;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_STATE_FFA30");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] { return native_projectile_collision_vector::Frame::quiet(state, cursor, position); };
    if (!quiet())
        return 0;
    const auto at = [&](std::uint32_t pc) {
        if (position)
            *position = pc;
    };

    auto &gp = state.gp;
    auto &flags = state.flags;
    at(0xffa30u);
    gp[edx] = physics_step_detail::r(state.memory, 0x4ecbd0u);
    if (!quiet())
        return 0xffa36u;
    at(0xffa36u);
    gp[edx] = physics_step_detail::r(state.memory, gp[edx] + 0x44u);
    if (!quiet())
        return 0xffa39u;
    at(0xffa39u);
    gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
    at(0xffa3eu);
    gp[eax] *= 3u;
    at(0xffa41u);
    gp[eax] = physics_step_detail::r(state.memory, gp[edx] + gp[eax] * 4u + 8u);
    if (!quiet())
        return 0xffa45u;
    at(0xffa45u);
    const auto state_word = physics_step_detail::r(state.memory, gp[eax] + 0x130u, 2);
    flags.minus(gp[ecx] & 0xffffu, state_word, 2);
    if (!quiet())
        return 0xffa4cu;
    at(0xffa4cu);
    if (!flags.zf && flags.sf == flags.of) {
        at(0xffa4eu);
        physics_step_detail::w(state.memory, state.observe, 0xffa4eu, gp[eax] + 0x130u, 2, gp[ecx] & 0xffffu);
        if (!quiet())
            return 0xffa55u;
    }
    at(0xffa55u);
    (void)state.pop();
    return complete;
}
} // namespace halo2::native_projectile_state_ffa30
