#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_object_gate {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::edi;

constexpr std::uint32_t object_lookup = 0xbcdf0u;
constexpr std::uint32_t lookup_call = 0xfe12bu;
constexpr std::uint32_t lookup_return = 0xfe130u;
constexpr std::uint32_t motion_gate = 0xfe4e1u;
constexpr std::uint32_t inspect_object = 0xfe149u;

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_OBJECT_GATE");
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

    at(0xfe12au);
    native_two_bone_solve::push_word(state, 0xfe12au, state.gp[edi]);
    if (!quiet())
        return lookup_call;
    at(lookup_call);
    native_two_bone_solve::push_word(state, lookup_call, lookup_return);
    invoke(object_lookup, lookup_call, false);
    if (!quiet())
        return lookup_return;
    at(lookup_return);
    state.flags.logic(state.gp[eax], 4);
    at(0xfe132u);
    if (state.flags.zf)
        return motion_gate;
    at(0xfe138u);
    state.xmm[0] = _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state.memory, state.gp[ebp] + 0x18cu)));
    if (!quiet())
        return 0xfe140u;
    at(0xfe140u);
    state.flags.scalar_compare(state.xmm[0], state.xmm[3], false);
    at(0xfe143u);
    return state.flags.cf || state.flags.zf ? motion_gate : inspect_object;
}
} // namespace halo2::native_projectile_contact_object_gate
