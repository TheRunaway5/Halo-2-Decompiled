#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_physical_protection_detail {
inline constexpr std::uint32_t entry = 0x2db4cau;
inline constexpr std::uint32_t import_site = 0x2db4d1u;

template<class State, class Call>
bool run(State &state, Call call) {
    if (state.image != SourcePhysicsContactImage::TitleUpdate15) return false;
    if constexpr (requires { state.selected_observation_pcs; })
        if (!state.selected_observation_pcs) return false;

    state.instruction_literal(entry);
    const auto byte_count = physics_step_detail::r(state.memory, state.gp[4] + 8u, 4);
    state.flags.minus(byte_count, 0, 4);
    state.instruction_literal(0x2db4cfu);
    if (byte_count == 0) {
        state.instruction_literal(0x2db4d7u);
        state.pop();
        state.gp[4] += 12u;
    } else {
        state.instruction_literal(import_site);
        const auto owner = physics_step_detail::r(state.memory, 0x41b648u, 4);
        call(state, owner, import_site, true);
    }
    return true;
}
} // namespace halo2::native_physical_protection_detail
