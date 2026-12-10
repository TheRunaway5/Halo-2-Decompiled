#pragma once

#include "physics/runtime/native_tu15_observed_collision_ray_clearance_fraction.hpp"

namespace halo2::native_tu15_ai_frame_collision_ray_clearance {
inline bool enabled(const physics_world_runtime_detail::WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_AI_FRAME_COLLISION_RAY_CLEARANCE");
        return value && *value;
    }();
    return state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx && !reference;
}
} // namespace halo2::native_tu15_ai_frame_collision_ray_clearance
