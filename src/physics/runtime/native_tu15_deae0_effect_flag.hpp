#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_flag {
using physics_world_runtime_detail::WorldState;

inline std::uint32_t run(WorldState &state, bool refresh_object) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_FLAG");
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
    const auto at = [&](std::uint32_t pc) {
        if (position)
            *position = pc;
    };

    if (refresh_object) {
        at(0xdecb8u);
        state.gp[7] = physics_step_detail::r(state.memory, state.gp[4] + 0x110u);
        if (!quiet())
            return 0xdecbfu;
    }
    at(0xdecbfu);
    state.gp[1] = physics_step_detail::r(state.memory, state.gp[6] + 0x1f0u);
    if (!quiet())
        return 0xdecc5u;
    at(0xdecc5u);
    state.gp[1] = state.flags.right(state.gp[1], 6u, 4, false);
    at(0xdecc8u);
    state.set(1, state.flags.logic(state.gp[1] & 1u, 1), 1, 0);
    at(0xdeccbu);
    physics_step_detail::w(state.memory, state.observe, 0xdeccbu, state.gp[4] + 0x13u, 1, state.reg(1, 1, 0));
    if (!quiet())
        return 0xdeccfu;
    at(0xdeccfu);
    return state.flags.zf ? 0xded37u : 0xdecd1u;
}
} // namespace halo2::native_deae0_effect_flag
