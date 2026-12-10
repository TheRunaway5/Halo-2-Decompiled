#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_replication_allocator_frame_detail {

using namespace native_object_tick_detail::boundary;

// The public allocator methods share this frame layout and register save
// order. The method-specific scope record is still the one in TU1.5.
template<class State>
void enter(State &state, std::uint32_t entry, std::uint32_t scope_record) {
    auto &gp = state.gp;
    const auto push = [&](auto offset, auto value) {
        state.instruction_literal(entry + offset);
        native_two_bone_solve::push_word(state, entry + offset, value);
    };
    const auto store = [&](auto offset, auto address, auto value) {
        state.instruction_literal(entry + offset);
        physics_step_detail::w(state.memory, state.observe, entry + offset, address, 4, value);
    };
    push(0x00u, gp[ebp]);
    state.instruction_literal(entry + 0x01u);
    gp[ebp] = gp[esp];
    push(0x03u, 0xffffffffu);
    push(0x05u, scope_record);
    push(0x0au, 0x32a738u);
    state.instruction_literal(entry + 0x0fu);
    gp[eax] = physics_step_detail::r(state.memory, state.fs_base);
    push(0x15u, gp[eax]);
    store(0x16u, state.fs_base, gp[esp]);
    state.instruction_literal(entry + 0x1du);
    gp[esp] = state.flags.minus(gp[esp], 0xcu, 4);
    push(0x20u, gp[ebx]);
    push(0x21u, gp[esi]);
    push(0x22u, gp[edi]);
    store(0x23u, gp[ebp] - 0x18u, gp[esp]);
    store(0x26u, gp[ebp] - 0x1cu, gp[ecx]);
    store(0x29u, gp[ebp] - 4u, 0);
}

template<class State>
void leave(State &state, std::uint32_t first, unsigned arguments) {
    auto &gp = state.gp;
    const auto pop = [&](auto offset, auto reg) {
        state.instruction_literal(first + offset);
        gp[reg] = state.pop();
    };
    state.instruction_literal(first);
    gp[ecx] = physics_step_detail::r(state.memory, gp[ebp] - 0x10u);
    state.instruction_literal(first + 3u);
    physics_step_detail::w(state.memory, state.observe, first + 3u, state.fs_base, 4, gp[ecx]);
    pop(10u, edi);
    pop(11u, esi);
    pop(12u, ebx);
    state.instruction_literal(first + 13u);
    gp[esp] = gp[ebp];
    pop(15u, ebp);
    state.instruction_literal(first + 16u);
    (void)state.pop();
    gp[esp] += arguments;
}

} // namespace halo2::native_replication_allocator_frame_detail
