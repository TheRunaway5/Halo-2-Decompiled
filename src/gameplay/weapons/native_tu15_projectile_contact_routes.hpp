#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_routes {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::esp;

inline bool reference_enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_ROUTES");
        return value && *value;
    }();
    return reference;
}

class Admission {
    WorldState &state;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;

public:
    explicit Admission(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    bool enabled() const {
        return !reference_enabled() && state.image == SourcePhysicsContactImage::TitleUpdate15 &&
            !state.active_mmx && quiet();
    }

    void at(std::uint32_t pc) const {
        if (position)
            *position = pc;
    }
};

inline std::uint32_t load_motion_inputs(WorldState &state, bool load_definition) {
    constexpr std::uint32_t load_axis = 0xfe4e5u;
    constexpr std::uint32_t motion_gate = 0xfe4ebu;
    const Admission admission(state);
    if (!admission.enabled())
        return 0;
    const auto stack = state.gp[esp];
    if (load_definition) {
        admission.at(0xfe4e1u);
        state.gp[ebx] = physics_step_detail::r(state.memory, stack + 0x3cu);
        if (!admission.quiet())
            return load_axis;
    }
    admission.at(load_axis);
    state.xmm[5] = _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state.memory, stack + 0x14u)));
    return motion_gate;
}

inline std::uint32_t route_rotation(WorldState &state) {
    constexpr std::uint32_t decide_rotation = 0xfeccdu;
    constexpr std::uint32_t rotate_vectors = 0xfecd3u;
    constexpr std::uint32_t publish_response = 0xfeef3u;
    const Admission admission(state);
    if (!admission.enabled())
        return 0;
    admission.at(0xfecc6u);
    state.flags.logic(physics_step_detail::r(state.memory, state.gp[ebp] + 0x12cu, 1) & 1u, 1);
    if (!admission.quiet())
        return decide_rotation;
    admission.at(decide_rotation);
    return state.flags.zf ? publish_response : rotate_vectors;
}
} // namespace halo2::native_projectile_contact_routes
