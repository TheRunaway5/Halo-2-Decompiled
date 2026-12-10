#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_replication_size_class_detail {

using namespace native_object_tick_detail::boundary;

// 335F60 selects the original small or large size-class table.
template<class State>
void select(State &state) {
    auto &gp = state.gp;
    const auto load = [&](std::uint32_t site, std::uint32_t address) {
        state.instruction_literal(site);
        return physics_step_detail::r(state.memory, address);
    };
    state.instruction_literal(0x335f60u);
    gp[eax] = gp[ecx];
    gp[ecx] = load(0x335f62u, gp[esp] + 4u);
    const auto threshold = load(0x335f66u, gp[eax] + 0x14u);
    state.flags.minus(gp[ecx], threshold, 4);
    state.instruction_literal(0x335f69u);
    gp[edx] = gp[ecx] - 1u;
    state.instruction_literal(0x335f6cu);
    const bool small = state.flags.sf != state.flags.of;
    gp[ecx] = load(small ? 0x335f6eu : 0x335f7cu, gp[eax] + (small ? 0x24u : 0x28u));
    gp[eax] = load(small ? 0x335f71u : 0x335f7fu, gp[eax] + (small ? 0x2cu : 0x30u));
    state.instruction_literal(small ? 0x335f74u : 0x335f82u);
    gp[edx] = state.flags.right(gp[edx], gp[ecx] & 0xffu, 4, true);
    gp[eax] = load(small ? 0x335f76u : 0x335f84u, gp[eax] + gp[edx] * 4u);
    state.instruction_literal(small ? 0x335f79u : 0x335f87u);
    (void)state.pop();
    gp[esp] += 4u;
}

} // namespace halo2::native_replication_size_class_detail
