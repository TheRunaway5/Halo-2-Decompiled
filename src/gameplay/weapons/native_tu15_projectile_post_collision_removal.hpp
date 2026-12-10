#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_post_collision_removal {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::esi;

constexpr std::uint32_t entry = 0xff0e7u;
constexpr std::uint32_t removal_call = 0xff0e8u;
constexpr std::uint32_t removal_return = 0xff0edu;

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_POST_COLLISION_REMOVAL");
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
    if (position)
        *position = entry;
    native_two_bone_solve::push_word(state,entry,state.gp[esi]);
    if (!quiet())
        return removal_call;
    if (position)
        *position = removal_call;
    native_two_bone_solve::push_word(state,removal_call,removal_return);
    invoke();
    return removal_return;
}
} // namespace halo2::native_projectile_post_collision_removal
