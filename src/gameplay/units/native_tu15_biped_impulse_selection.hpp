#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_tu15_biped_impulse_selection {

template<class State, class Wake>
void wake_inactive_component(State &state, Wake wake) {
    native_frame_callbacks::Boundary<State> frame{{state, nullptr, 0x1cd966, 0x1cd96a, 0}};
    if (frame.admitted()) {
        if (frame.test(std::uint8_t(state.gp[0]), 1)) {
            frame.at(0x1cd968);
            return;
        }
        frame.push(0x1cd96a, 0x1cd96f);
        wake(state);
        return;
    }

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
    native_frame_callbacks::Boundary<State> frame{{state, nullptr, 0x1cd99a, 0x1cd9ac, 0}};
    if (frame.admitted()) {
        // Read the component count once. Each row is an ordered store,
        // including when the stack aliases the component or an observer
        // rejects a committed row. Preserve the flags seen by that store.
        const auto count = registers[ecx] = frame.read(0x1cd99a, registers[esi] + 0x74);
        registers[eax] = 0;
        frame.test(count);
        if (si(count) > 0) {
            for (std::uint32_t row = 0; row < count; ++row) {
                frame.store(0x1cd9a3, stack + 0x34 + row * 4, row);
                registers[eax] = row + 1;
                frame.equal(registers[eax], count);
            }
        }
        frame.store(0x1cd9ac, stack + 0x14, count);
        return;
    }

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
