#pragma once

#include "physics/runtime/native_tu15_observed_collision_ray_clearance_fraction.hpp"
#include "physics/runtime/native_tu15_observed_collision_ray_cluster_cleanup.hpp"
#include "physics/runtime/native_tu15_observed_collision_ray_entry.hpp"

namespace halo2::native_tu15_ai_frame_collision_ray_endpoint {
inline bool enabled(const physics_world_runtime_detail::WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_AI_FRAME_COLLISION_RAY_ENDPOINT");
        return value && *value;
    }();
    return state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx &&
        !reference && !native_collision_ray_detail::reference_mode() && !native_collision_ray_detail::bypass();
}

template<class State>
struct Frame {
    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(std::uint32_t pc) {
        native_tu15_observed_collision_ray_clearance_fraction::at(state, pc);
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }

    template<class Child>
    void child(std::uint32_t pc, std::uint32_t return_pc, const Child &invoke) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, return_pc);
        invoke(state);
    }
};

template<class State>
bool publish(State &state, bool clear_traversal) {
    Frame frame{state};
    return native_tu15_observed_collision_ray_entry::publish_endpoint_state(frame, clear_traversal);
}

template<class State, class InstanceTree, class FindLeaf, class LocatePoint>
bool prepare(State &state, const InstanceTree &instance_tree, const FindLeaf &find_leaf, const LocatePoint &locate_point) {
    Frame frame{state};
    return native_tu15_observed_collision_ray_entry::prepare_clearance_state(frame, instance_tree, find_leaf, locate_point);
}
} // namespace halo2::native_tu15_ai_frame_collision_ray_endpoint
