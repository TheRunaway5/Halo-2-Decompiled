#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"
#include "platform/native_tu15_millisecond_clock.hpp"

namespace halo2::native_millisecond_clock_detail {

template<bool Literal, std::uint32_t Entry, std::uint32_t Pointer, class State>
void run_scalar_clock(State& state) {
    const auto observe = [&](std::uint32_t site) {
        if constexpr (Literal) state.instruction_literal(site);
        else if (state.services.instruction) state.services.instruction(site);
    };
    observe(Entry);
    state.gp[0] = physics_step_detail::r(state.memory, Pointer);
    observe(Entry + 5u);
    state.gp[0] = physics_step_detail::r(state.memory, state.gp[0]);
    observe(Entry + 7u);
    state.pop();
}

template<bool Literal, class State>
void run_fixed_tu15(State& state) {
    // Keep the original scalar reads and each compiler input's observer
    // policy when the caller explicitly selects the comparison mode.
    if (reference_mode()) run_scalar_clock<Literal, 0x33b590u, 0x41b774u>(state);
    else run_admitted(state);
}

template<class State>
void run_fixed_mappack11(State& state) {
    run_scalar_clock<false, 0x337a40u, 0x417cd4u>(state);
}

} // namespace halo2::native_millisecond_clock_detail
