#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1864e0_agent_call {

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_AGENT_CALL");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State, class Dispatch>
void run(State &state, Dispatch dispatch) {
    using namespace native_tu15_combat_action_1864e0_contact_query;
    at(state, 0x186636u);
    const auto table_entry = state.gp[ecx] + 4u * state.gp[eax] + 0x218cu;
    const auto target = physics_step_detail::r(state.memory, table_entry, 4);
    native_two_bone_solve::push_word(state, 0x186636u, 0x18663du);
    dispatch(state, target, 0x186636u, false);
}

} // namespace halo2::native_tu15_combat_action_1864e0_agent_call
