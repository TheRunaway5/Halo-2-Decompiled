#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include <cstdlib>

namespace halo2::native_projectile_response_vector_gate {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t use_deflection = 0xfeabeu;
constexpr std::uint32_t skip_deflection = 0xfecc6u;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_RESPONSE_VECTOR_GATE");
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
    const auto local = [&](unsigned offset) { return state.gp[esp] + offset; };
    auto &x = state.xmm;
    auto &flags = state.flags;
    const auto load_lane = [&](std::uint32_t pc, unsigned offset) {
        at(pc);
        x[1] = _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state.memory, local(offset))));
        return quiet();
    };
    const auto compare_lane = [&](std::uint32_t cmp, std::uint32_t lahf, std::uint32_t test, std::uint32_t branch) {
        at(cmp);
        flags.scalar_compare(x[1], x[0], true);
        at(lahf);
        state.set(eax, flags.bits() | 2u, 1, 8);
        at(test);
        flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(branch);
        return flags.pf;
    };

    at(0xfea79u);
    state.gp[ecx] = physics_step_detail::r(state.memory, local(0x3cu));
    if (!quiet())
        return 0xfea7du;
    at(0xfea7du);
    flags.logic(physics_step_detail::r(state.memory, state.gp[ecx] + 0xbcu, 1) & 1u, 1);
    if (!quiet())
        return 0xfea84u;
    at(0xfea84u);
    if (flags.zf)
        return skip_deflection;
    if (!load_lane(0xfea8au, 0x10u))
        return 0xfea90u;
    at(0xfea90u);
    x[0] = _mm_xor_ps(x[0], x[0]);
    if (compare_lane(0xfea93u, 0xfea96u, 0xfea97u, 0xfea9au))
        return use_deflection;
    if (!load_lane(0xfea9cu, 0x14u))
        return 0xfeaa2u;
    if (compare_lane(0xfeaa2u, 0xfeaa5u, 0xfeaa6u, 0xfeaa9u))
        return use_deflection;
    if (!load_lane(0xfeaabu, 0x18u))
        return 0xfeab1u;
    return compare_lane(0xfeab1u, 0xfeab4u, 0xfeab5u, 0xfeab8u) ? use_deflection : skip_deflection;
}
} // namespace halo2::native_projectile_response_vector_gate
