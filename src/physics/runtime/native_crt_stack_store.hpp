#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_crt_stack {

template<class State>
void push(State& state, std::uint32_t site, std::uint32_t value) {
    auto& stack_pointer = state.gp[4];
    const auto destination = stack_pointer - 4u;
    if (state.observe) {
        // A failed write leaves ESP unchanged. A write observer sees the
        // retired ESP, and can still change it for the next instruction.
        const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
            stack_pointer = destination;
            state.observe(record);
        };
        physics_step_detail::w(state.memory, commit, site, destination, 4, value);
    } else {
        physics_step_detail::w(state.memory, state.observe, site, destination, 4, value);
        stack_pointer = destination;
    }
}

} // namespace halo2::native_crt_stack
