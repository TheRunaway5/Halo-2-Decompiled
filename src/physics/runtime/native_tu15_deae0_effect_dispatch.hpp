#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>
#include <optional>

namespace halo2::native_deae0_effect_dispatch {
using physics_world_runtime_detail::WorldState;

struct Next {
    std::uint32_t target;
    bool resume_trace = false;
};

template <class Resolve>
std::optional<Next> run(WorldState &state, Resolve resolve) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_DISPATCH");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return {};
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
        return {};
    const auto at = [&](std::uint32_t site) {
        if (position)
            *position = site;
    };

    at(0xdeecau);
    state.gp[2] = physics_step_detail::r(state.memory, state.gp[6], 1);
    if (!quiet())
        return Next{0xdeecdu, true};
    at(0xdeecdu);
    state.gp[2] = state.flags.increment(state.gp[2], 4, true);
    at(0xdeeceu);
    const auto raw = physics_step_detail::r(state.memory, 0xdf5d4u + state.gp[2] * 4u);
    return Next{resolve(raw)};
}
} // namespace halo2::native_deae0_effect_dispatch
