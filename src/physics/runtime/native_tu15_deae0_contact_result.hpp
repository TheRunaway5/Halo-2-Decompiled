#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_contact_result {
using physics_world_runtime_detail::WorldState;

inline std::uint32_t continue_from_result(WorldState &state, std::uint32_t *position) {
    if (position)
        *position = 0xdf061u;
    state.flags.logic(state.reg(0, 1), 1);
    if (position)
        *position = 0xdf063u;
    return state.flags.zf ? 0xdf0ccu : 0xdf065u;
}

template <class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_CONTACT_RESULT");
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
    if (position)
        *position = 0xdf05cu;
    native_two_bone_solve::push_word(state, 0xdf05cu, 0xdf061u);
    invoke();
    if (!quiet())
        return 0xdf061u;
    return continue_from_result(state, position);
}
} // namespace halo2::native_deae0_contact_result
