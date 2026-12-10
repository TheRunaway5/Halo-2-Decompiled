#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_mode {
using physics_world_runtime_detail::WorldState;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_MODE");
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

    at(0xdec38u);
    state.flags.minus(physics_step_detail::r(state.memory, state.gp[3] + 0x34cu, 2), 1u, 2);
    if (!quiet())
        return 0xdec40u;
    at(0xdec40u);
    if (!state.flags.zf)
        return 0xdec51u;
    at(0xdec42u);
    state.xmm[5] = _mm_setzero_ps();
    at(0xdec45u);
    state.gp[7] = physics_step_detail::r(state.memory, state.gp[4] + 0x110u);
    if (!quiet())
        return 0xdec4cu;
    at(0xdec4cu);
    return 0xded37u;
}
} // namespace halo2::native_deae0_effect_mode
