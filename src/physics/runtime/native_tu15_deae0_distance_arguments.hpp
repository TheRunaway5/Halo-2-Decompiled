#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_distance_arguments {
using physics_world_runtime_detail::WorldState;
constexpr std::uint32_t continuation = 0xdf07fu;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_DISTANCE_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    };
    if (!quiet())
        return 0;
    const auto at = [&](std::uint32_t site) {
        if (position)
            *position = site;
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
    };
    auto &gp = state.gp;

    at(0xdf065u);
    gp[2] = physics_step_detail::r(state.memory, gp[3] + 0x390u);
    if (!quiet())
        return 0xdf06bu;
    at(0xdf06bu);
    gp[0] = gp[4] + 0x64u;
    push(0xdf06fu, gp[0]);
    if (!quiet())
        return 0xdf070u;
    at(0xdf070u);
    gp[0] = physics_step_detail::r(state.memory, gp[4] + 0x114u);
    if (!quiet())
        return 0xdf077u;
    at(0xdf077u);
    gp[1] = gp[3] + 0x444u;
    push(0xdf07du, gp[1]);
    if (!quiet())
        return 0xdf07eu;
    push(0xdf07eu, gp[2]);
    return continuation;
}
} // namespace halo2::native_deae0_distance_arguments
