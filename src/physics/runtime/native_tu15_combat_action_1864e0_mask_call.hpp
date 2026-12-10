#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1864e0_mask_call {

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_MASK_CALL");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State, class Child>
void run(State &state, Child child) {
    native_tu15_combat_action_1864e0_contact_query::at(state, 0x186578u);
    native_two_bone_solve::push_word(state, 0x186578u, 0x18657du);
    child(state);
}

} // namespace halo2::native_tu15_combat_action_1864e0_mask_call
