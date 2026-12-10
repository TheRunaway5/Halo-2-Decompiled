#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_map_phase_preparation_tu15 {

// 191A10 starts map-load phase 1. A zero AL also opens a nested resource
// partition using the current partition's lower and upper bounds.
template<class State>
void prepare_map_phase(State &state) {
    constexpr std::uint32_t depth = 0x4f2cf0u;
    constexpr std::uint32_t lower_bounds = 0x4f2cfcu;
    constexpr std::uint32_t upper_bounds = 0x4f2d10u;
    constexpr std::uint32_t resource_phase = 0x4f9b64u;
    auto &gp = state.gp;
    const auto mark = [&](std::uint32_t address) { state.instruction_literal(address); };
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto write = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        mark(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };

    mark(0x191a10u);
    const bool opens_partition = state.flags.logic(gp[0] & 0xffu, 1) == 0;
    write(0x191a12u, resource_phase, 1);
    mark(0x191a1cu);
    if (opens_partition) {
        mark(0x191a1eu);
        gp[0] = read(depth);
        mark(0x191a23u);
        gp[2] = read(lower_bounds + 4u * gp[0]);
        write(0x191a2au, lower_bounds + 4u * (gp[0] + 1u), gp[2]);
        mark(0x191a31u);
        gp[1] = gp[0] + 1u;
        mark(0x191a34u);
        gp[0] = read(depth);
        mark(0x191a39u);
        gp[2] = read(upper_bounds + 4u * gp[0]);
        write(0x191a40u, upper_bounds + 4u * (gp[0] + 1u), gp[2]);
        write(0x191a47u, depth, gp[1]);
    }

    mark(0x191a4du);
    state.pop();
}

} // namespace halo2::native_campaign_map_phase_preparation_tu15
