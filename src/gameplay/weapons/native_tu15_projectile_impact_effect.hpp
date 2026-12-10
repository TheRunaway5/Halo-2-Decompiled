#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_impact_effect {

template<unsigned Response>
void select(physics_world_runtime_detail::WorldState &state) {
    static_assert(Response < 6);
    if constexpr (Response == 0) {
        using namespace physics_step_detail;
        const auto flags_address = state.gp[3] + 0x12cu;
        state.instruction_literal(0x100118u);
        const auto flags = state.flags.logic(r(state.memory, flags_address, 4) | 0x200u, 4);
        w(state.memory, state.observe, 0x100118u, flags_address, 4, flags);
        state.instruction_literal(0x100122u);
        state.gp[0] = 0xfu;
        state.instruction_literal(0x100127u);
    } else {
        constexpr auto pc = 0x100129u + 7u * (Response - 1u);
        state.instruction_literal(pc);
        state.gp[0] = 0xfu + Response;
        if constexpr (Response < 5) state.instruction_literal(pc + 5u);
    }
}

inline void prepare_presentation(physics_world_runtime_detail::WorldState &state) {
    using namespace physics_step_detail;
    auto &gp = state.gp;
    const auto address = [&](unsigned offset) { return gp[4] + offset; };
    const auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto push = [&](std::uint32_t pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
    };

    at(0x10014au); gp[1] = address(0xf0u);
    push(0x100151u, 1);
    at(0x100152u); gp[2] = address(0xf0u);
    push(0x100159u, 2);
    at(0x10015au); gp[2] = r(state.memory, address(0x4cu), 4);
    at(0x10015eu); gp[1] = address(0xf0u);
    push(0x100165u, 1);
    push(0x100166u, 2);
    push(0x100167u, 0);
    at(0x100168u); gp[0] = r(state.memory, address(0x38u), 4);
    push(0x10016cu, 0);
    at(0x10016du); gp[0] = r(state.memory, address(0x244u), 4);
    at(0x100174u); gp[1] = gp[5] + 8u;
    push(0x100177u, 1);
    at(0x100178u); gp[7] = address(0x118u);
    at(0x10017fu); gp[2] = address(0x114u);
    at(0x100186u); gp[1] = address(0x110u);
}

} // namespace halo2::native_projectile_impact_effect
