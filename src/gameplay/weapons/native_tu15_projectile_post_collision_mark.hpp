#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <cstdlib>

namespace halo2::native_projectile_post_collision_mark {

constexpr std::uint32_t mark_site = 0xff03fu;
constexpr std::uint32_t notify_call = 0xff043u;
constexpr std::uint32_t notify_return = 0xff048u;

inline void mark_object(physics_world_runtime_detail::WorldState &state) {
    const auto address = state.gp[native_world_leaves_detail::edi] + 4u;
    const auto before = physics_step_detail::r(state.memory, address, 4);
    auto flags = state.flags;
    const auto marked = flags.logic(before | 1u, 4);
    native_two_bone_solve::store_and_commit(state, mark_site, address, marked,
        [&] { state.flags = flags; });
}

template<class Invoke>
std::uint32_t run(physics_world_runtime_detail::WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_POST_COLLISION_MARK");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;

    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        return native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    };
    if (!quiet())
        return 0;
    if (position)
        *position = mark_site;
    mark_object(state);

    if (!quiet())
        return notify_call;
    if (position)
        *position = notify_call;
    native_two_bone_solve::push_word(state, notify_call, notify_return);
    invoke();
    return notify_return;
}

} // namespace halo2::native_projectile_post_collision_mark
