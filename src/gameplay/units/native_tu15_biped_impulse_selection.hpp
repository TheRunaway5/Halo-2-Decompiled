#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"

namespace halo2::native_tu15_biped_impulse_selection {

template<class State, class Wake>
void wake_inactive_component(State &state, Wake wake) {
    state.instruction_literal(0x1cd966u);
    state.flags.logic(state.reg(0, 1), 1);
    state.instruction_literal(0x1cd968u);
    if (state.flags.zf) {
        state.instruction_literal(0x1cd96au);
        state.push(0x1cd96au, 0x1cd96fu);
        wake(state);
    }
}

template<class State>
void select_all_component_rows(State &state) {
    using namespace physics_step_detail;
    enum Register { eax, ecx, esp = 4, esi = 6 };
    auto &registers = state.gp;
    const auto stack = registers[esp];
    state.instruction_literal(0x1cd99au);
    const auto count = registers[ecx] = r(state.memory, registers[esi] + 0x74u);
    state.instruction_literal(0x1cd99du);
    registers[eax] = state.flags.logic(0, 4);
    state.instruction_literal(0x1cd99fu);
    state.flags.logic(count, 4);
    state.instruction_literal(0x1cd9a1u);
    if (si(count) > 0) {
        do {
            const auto row = registers[eax];
            state.instruction_literal(0x1cd9a3u);
            w(state.memory, state.observe, 0x1cd9a3u, stack + 0x34u + row * 4u, 4, row);
            state.instruction_literal(0x1cd9a7u);
            registers[eax] = state.flags.increment(row, 4, false);
            state.instruction_literal(0x1cd9a8u);
            state.flags.minus(registers[eax], count, 4);
            state.instruction_literal(0x1cd9aau);
        } while (si(registers[eax]) < si(count));
    }
    state.instruction_literal(0x1cd9acu);
    w(state.memory, state.observe, 0x1cd9acu, stack + 0x14u, 4, count);
}

} // namespace halo2::native_tu15_biped_impulse_selection
