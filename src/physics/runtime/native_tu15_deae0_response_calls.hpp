#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_response_calls {
using physics_world_runtime_detail::WorldState;

inline bool reference_requested() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_RESPONSE_CALLS");
        return value && *value;
    }();
    return reference;
}

template<std::uint32_t Site, std::uint32_t Return>
bool push_return(WorldState &state) {
    static_assert((Site == 0xdee73u && Return == 0xdee78u) ||
                  (Site == 0xdeec5u && Return == 0xdeecau));
    if (reference_requested() || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;
    if (const auto *cursor = state.live_instruction_cursor()) {
        if (!WorldState::has_literal_service_sites(*cursor) ||
            (state.observe && !cursor->observation_only_stores) ||
            (cursor->first_trace && *cursor->first_trace) || (cursor->second_trace && *cursor->second_trace))
            return false;
        *cursor->position = Site;
    } else if (state.services.instruction || state.observe) {
        return false;
    }
    native_two_bone_solve::push_word(state, Site, Return);
    return true;
}
} // namespace halo2::native_deae0_response_calls
