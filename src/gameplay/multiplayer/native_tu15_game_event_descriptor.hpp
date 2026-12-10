#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_game_event_descriptor_detail {

// The original registration table uses these two +10 methods to select
// which packet descriptors hold entity references.
template<class State>
bool run_entity_reference_method(State &state, std::uint32_t target) {
    using native_object_tick_detail::boundary::eax;
    switch (target) {
    case 0xa5e80u:
        state.instruction_literal(target);
        state.set(eax, state.flags.logic(0, 1), 1, 0);
        break;
    case 0xa6780u:
        state.instruction_literal(target);
        state.set(eax, 1, 1, 0);
        break;
    default:
        return false;
    }
    state.instruction_literal(target + 2u);
    (void)state.pop();
    return true;
}

} // namespace halo2::native_game_event_descriptor_detail
