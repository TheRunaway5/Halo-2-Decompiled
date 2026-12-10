#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_pickup_queries_detail {

// CF060 receives the unit's full handle in EAX. The object header pool is
// indexed by the low half; its row points at the unit's live object body.
template<class State>
void carried_powerup(State &state) {
    using physics_step_detail::r;
    auto &gp = state.gp;
    constexpr unsigned eax = 0, ecx = 1, edx = 2;
    state.instruction_literal(0xcf060u);
    gp[ecx] = r(state.memory, 0x4ecbd0u);
    state.instruction_literal(0xcf066u);
    gp[edx] = r(state.memory, gp[ecx] + 0x44u);
    state.instruction_literal(0xcf069u);
    const auto index = state.flags.logic(gp[eax] & 0xffffu, 4);
    gp[eax] = index;
    state.instruction_literal(0xcf06eu);
    gp[eax] = index * 3u;
    state.instruction_literal(0xcf071u);
    const auto unit = r(state.memory, gp[edx] + gp[eax] * 4u + 8u);
    gp[eax] = unit;
    state.instruction_literal(0xcf075u);
    gp[eax] = r(state.memory, gp[eax] + 0x238u);
    state.instruction_literal(0xcf07bu);
    (void)state.pop();
}

// 13B360 tests the current session option without touching the rest of the
// caller's result register. The caller decides whether to defer the pickup.
template<class State>
void deferred_session(State &state) {
    using physics_step_detail::r;
    auto &gp = state.gp;
    constexpr unsigned eax = 0, ecx = 1, edx = 2;
    state.instruction_literal(0x13b360u);
    gp[ecx] = r(state.memory, 0x4f3218u);
    state.instruction_literal(0x13b366u);
    const auto mode = r(state.memory, gp[ecx] + 0xcu, 1u);
    state.set(edx, mode, 1, 0);
    state.instruction_literal(0x13b369u);
    state.set(eax, state.flags.logic(0u, 1), 1, 0);
    state.instruction_literal(0x13b36bu);
    state.flags.minus(mode, 4u, 1);
    state.instruction_literal(0x13b36eu);
    if (state.flags.zf) {
        state.instruction_literal(0x13b370u);
        state.set(eax, 1u, 1, 0);
    }
    state.instruction_literal(0x13b372u);
    (void)state.pop();
}

} // namespace halo2::native_pickup_queries_detail
