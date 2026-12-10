#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_result {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t special_contact = 0xfe969u;
constexpr std::uint32_t no_ray_hit = 0xfe97cu;
constexpr std::uint32_t publish_time = 0xfe991u;
constexpr std::uint32_t travel_distance = 0xfe997u;

inline bool reference_enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_RESULT");
        return value && *value;
    }();
    return reference;
}

template<class Invoke>
std::uint32_t run(WorldState &state, std::uint32_t entry, Invoke invoke) {
    if (reference_enabled() || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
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
    const auto local = [&](unsigned offset) { return state.gp[esp] + offset; };
    const auto scalar = [&](unsigned offset) {
        return _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state.memory, local(offset))));
    };

    auto &x = state.xmm;
    if (entry == special_contact) {
        at(special_contact);
        state.gp[eax] = physics_step_detail::r(state.memory, local(0x12cu));
        if (!quiet())
            return 0xfe970u;
        at(0xfe970u);
        state.gp[ecx] = 1u;
        at(0xfe975u);
        native_two_bone_solve::push_word(state, 0xfe975u, 0xfe97au);
        invoke();
        if (!quiet())
            return 0xfe97au;
        at(0xfe97au);
    } else if (entry == no_ray_hit) {
        at(no_ray_hit);
        x[1] = scalar(0x58u);
        if (!quiet())
            return 0xfe982u;
        at(0xfe982u);
        x[2] = scalar(0x54u);
        if (!quiet())
            return 0xfe988u;
        at(0xfe988u);
        x[0] = scalar(0x5cu);
        if (!quiet())
            return 0xfe98eu;
        at(0xfe98eu);
        x[3] = _mm_xor_ps(x[3], x[3]);
    }
    at(publish_time);
    physics_step_detail::w(state.memory, state.observe, publish_time, local(0x20u), 4,
        physics_step_detail::u(_mm_cvtss_f32(x[3])));
    return travel_distance;
}
} // namespace halo2::native_projectile_contact_result
