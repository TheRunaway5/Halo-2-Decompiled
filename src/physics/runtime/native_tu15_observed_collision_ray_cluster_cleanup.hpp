#pragma once

#include "physics/runtime/native_tu15_collision_ray.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"

namespace halo2::native_tu15_observed_collision_ray_cluster_cleanup {
inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_OBSERVED_COLLISION_RAY_CLUSTER_CLEANUP");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference &&
        !native_collision_ray_detail::reference_mode() && !native_collision_ray_detail::bypass();
}

template<class State>
void clear_plane(State &state) {
    const auto *cursor = state.immutable_cursor.cursor;
    if (cursor && !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace)) {
        // XORPS and the following jump have no observable access between them.
        state.xmm[3] = _mm_setzero_ps();
        *cursor->position = 0x16cc56u;
        return;
    }
    if (state.instruction_cursor || state.services.instruction) state.instruction_literal(0x16cc53u);
    state.xmm[3] = _mm_setzero_ps();
    if (state.instruction_cursor || state.services.instruction) state.instruction_literal(0x16cc56u);
}

template<class State>
void restore_mask(State &state) {
    constexpr std::uint32_t site = 0x16cc58u;
    const auto *cursor = state.immutable_cursor.cursor;
    if (cursor && !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace)) {
        *cursor->position = site;
    } else if (state.instruction_cursor || state.services.instruction) {
        state.instruction_literal(site);
    }
    using native_world_leaves_detail::ebx;
    using native_world_leaves_detail::esp;
    state.gp[ebx] = physics_step_detail::r(state.memory, state.gp[esp] + 0x458u, 4);
}
} // namespace halo2::native_tu15_observed_collision_ray_cluster_cleanup
