#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_fraction_terminal {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esp;
using physics_step_detail::f;
using physics_step_detail::r;

constexpr std::uint32_t notify_contact = 0xfe7bbu;
constexpr std::uint32_t notification_call = 0xfe7cau;
constexpr std::uint32_t notification_return = 0xfe7cfu;
constexpr std::uint32_t unit_fraction = 0xfe7d1u;
constexpr std::uint32_t apply_fraction = 0xfe7d9u;

template<class Invoke>
std::uint32_t run(WorldState &state, std::uint32_t entry, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_FRACTION_TERMINAL");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        return native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    };
    if (!quiet())
        return 0;
    const auto at = [&](std::uint32_t pc) {
        if (position)
            *position = pc;
    };

    if (entry == unit_fraction) {
        at(unit_fraction);
        state.xmm[0] = _mm_set_ss(f(r(state.memory,0x46a0d0u)));
        return apply_fraction;
    }

    at(notify_contact);
    state.gp[eax] = r(state.memory,state.gp[esp]+0x12cu);
    if (!quiet())
        return 0xfe7c2u;
    at(0xfe7c2u); state.gp[ecx] = 1u;
    at(0xfe7c7u); state.xmm[0] = state.xmm[3];
    at(notification_call);
    native_two_bone_solve::push_word(state,notification_call,notification_return);
    invoke();
    if (!quiet())
        return notification_return;
    at(notification_return);
    return apply_fraction;
}
} // namespace halo2::native_projectile_contact_fraction_terminal
