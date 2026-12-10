#pragma once

#include "halo2/physics_contact_record.hpp"
#include <type_traits>

namespace halo2::native_tu15_damage_tail_observation {

// LiveSupport enters the TU1.5 body directly. The paired damage owner
// retains its existing address projection for both executable images.
struct LivePc {};

template<class State, class ObservePc>
bool title_update(const State &state, const ObservePc &) {
    return std::is_same_v<ObservePc, LivePc> || state.image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class State, class ObservePc>
std::uint32_t site(State &state, ObservePc &observe_pc, std::uint32_t actual) {
    if constexpr (std::is_same_v<ObservePc, LivePc>) {
        state.instruction_literal(actual);
        return actual;
    } else {
        const auto address = observe_pc(actual - 0xf50u, actual);
        if (state.services.instruction) state.services.instruction(address);
        return address;
    }
}

template<class State, class ObservePc>
void instruction(State &state, ObservePc &observe_pc, std::uint32_t actual) {
    if constexpr (std::is_same_v<ObservePc, LivePc>)
        state.instruction_literal(actual);
    else if (state.services.instruction)
        state.services.instruction(observe_pc(actual - 0xf50u, actual));
}

} // namespace halo2::native_tu15_damage_tail_observation
