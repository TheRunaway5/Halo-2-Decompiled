#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_menu_local_user_comparator_tu15 {

// 13B0E0 is the menu roster's qsort comparator. It compares signed 16-bit
// slot IDs with the -1 sentinel after every live slot.
template<class State>
void compare_local_user_slots(State &state) {
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto mark = [&](std::uint32_t site) { state.instruction_literal(site); };
    const auto return_positive = [&] {
        mark(0x13b0f9u);
        gp[0] = 1;
        mark(0x13b0feu);
        state.pop();
    };

    mark(0x13b0e0u);
    gp[0] = physics_step_detail::r(state.memory, gp[4] + 4u);
    mark(0x13b0e4u);
    const auto left = physics_step_detail::r(state.memory, gp[0], 2);
    state.set(1, left, 2, 0);
    mark(0x13b0e7u);
    flags.minus(left, 0xffffu, 2);
    mark(0x13b0ebu);
    gp[2] = physics_step_detail::r(state.memory, gp[4] + 8u);
    mark(0x13b0efu);
    const auto right = physics_step_detail::r(state.memory, gp[2], 2);
    state.set(0, right, 2, 0);
    mark(0x13b0f2u);
    if (flags.zf) {
        mark(0x13b0f4u);
        flags.minus(right, left, 2);
        mark(0x13b0f7u);
        if (!flags.zf) {
            return_positive();
            return;
        }
    } else {
        mark(0x13b0ffu);
        flags.minus(right, 0xffffu, 2);
        mark(0x13b103u);
        if (flags.zf) {
            mark(0x13b105u);
            gp[0] = flags.logic(0xffffffffu, 4);
            mark(0x13b108u);
            state.pop();
            return;
        }
    }

    mark(0x13b109u);
    flags.minus(left, right, 2);
    mark(0x13b10cu);
    if (!flags.zf && flags.sf == flags.of) {
        return_positive();
        return;
    }

    mark(0x13b10eu);
    gp[2] = flags.logic(0, 4);
    mark(0x13b110u);
    flags.minus(left, right, 2);
    mark(0x13b113u);
    state.set(2, flags.sf == flags.of, 1, 0);
    mark(0x13b116u);
    gp[2] = flags.increment(gp[2], 4, true);
    mark(0x13b117u);
    gp[0] = gp[2];
    mark(0x13b119u);
    state.pop();
}

} // namespace halo2::native_campaign_menu_local_user_comparator_tu15
