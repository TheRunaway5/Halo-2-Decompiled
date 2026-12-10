#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_deflection_vector {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xfeadfu;

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_DEFLECTION_VECTOR");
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
    const auto local = [&](unsigned offset) { return gp[esp] + offset; };
    const auto publish = [&](std::uint32_t pc, unsigned offset, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, local(offset), 4, value);
    };

    at(0xfeabeu);
    gp[eax] = physics_step_detail::r(state.memory, local(0x14u));
    if (!quiet())
        return 0xfeac2u;
    at(0xfeac2u);
    gp[edx] = physics_step_detail::r(state.memory, local(0x10u));
    if (!quiet())
        return 0xfeac6u;
    at(0xfeac6u);
    gp[ecx] = physics_step_detail::r(state.memory, local(0x18u));
    if (!quiet())
        return 0xfeacau;
    publish(0xfeacau, 0x34u, gp[eax]);
    if (!quiet())
        return 0xfeaceu;
    at(0xfeaceu);
    gp[eax] = local(0x30u);
    publish(0xfead2u, 0x30u, gp[edx]);
    if (!quiet())
        return 0xfead6u;
    publish(0xfead6u, 0x38u, gp[ecx]);
    if (!quiet())
        return 0xfeadau;
    at(0xfeadau);
    native_two_bone_solve::push_word(state, 0xfeadau, continuation);
    invoke();
    return continuation;
}
} // namespace halo2::native_projectile_deflection_vector
