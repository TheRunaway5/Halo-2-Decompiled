#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_pending_shots {

template<class State, class Spawn>
void run(State &state, Spawn spawn) {
    using namespace physics_step_detail;
    using namespace native_world_leaves_detail;
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto slot = [&](unsigned offset) { return gp[esp] + offset; };
    auto read_at = [&](std::uint32_t pc, std::uint32_t address, unsigned size = 4) {
        at(pc);
        return r(state.memory, address, size);
    };
    auto push_at = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    };
    auto pop_at = [&](std::uint32_t pc) {
        at(pc);
        return state.pop();
    };

    gp[ecx] = read_at(0x102980u, 0x4ecbd0u);
    gp[edx] = read_at(0x102986u, gp[ecx] + 0x44u);
    push_at(0x102989u, gp[ebx]);
    push_at(0x10298au, gp[ebp]);
    gp[ebp] = read_at(0x10298bu, slot(0xcu));
    at(0x10298fu); gp[eax] = gp[ebp];
    at(0x102991u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
    at(0x102996u); gp[eax] *= 3u;
    gp[eax] = read_at(0x102999u, gp[edx] + gp[eax] * 4u + 8u);
    gp[ecx] = read_at(0x10299du, gp[eax]);
    gp[edx] = read_at(0x10299fu, 0x4f0414u);
    at(0x1029a5u); gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
    at(0x1029abu); gp[ecx] = native_projectile_abi::shift_index<4>(state, gp[ecx]);
    gp[ebx] = read_at(0x1029aeu, gp[edx] + gp[ecx] + 8u);
    gp[ecx] = read_at(0x1029b2u, gp[ebx] + 0x2d0u);
    push_at(0x1029b8u, gp[edi]);
    at(0x1029b9u); gp[edi] = flags.logic(0u, 4);
    at(0x1029bbu); flags.logic(gp[ecx], 4);
    at(0x1029bdu); w(state.memory, state.observe, 0x1029bdu, slot(0x10u), 4, gp[eax]);
    at(0x1029c1u);

    if (!flags.zf && flags.sf == flags.of) {
        push_at(0x1029c3u, gp[esi]);
        at(0x1029c4u); gp[esi] = gp[eax] + 0x1a8u;
        at(0x1029cau);
        do {
            const auto pending = read_at(0x1029d0u, gp[esi], 1);
            flags.logic(pending & 2u, 1);
            at(0x1029d3u);
            if (!flags.zf) {
                push_at(0x1029d5u, gp[edi]);
                push_at(0x1029d6u, gp[ebp]);
                push_at(0x1029d7u, 0x1029dcu);
                spawn(state);
                at(0x1029dcu);
                const auto current = r(state.memory, gp[esi], 1);
                w(state.memory, state.observe, 0x1029dcu, gp[esi], 1, flags.logic(current & 0xfdu, 1));
                gp[eax] = read_at(0x1029dfu, slot(0x14u));
            }
            gp[ecx] = read_at(0x1029e3u, gp[ebx] + 0x2d0u);
            at(0x1029e9u); gp[edi] = flags.increment(gp[edi], 4, false);
            at(0x1029eau); gp[esi] = flags.plus(gp[esi], 0x34u, 4);
            at(0x1029edu); flags.minus(gp[edi], gp[ecx], 4);
            at(0x1029efu);
        } while (flags.sf != flags.of);
        gp[esi] = pop_at(0x1029f1u);
    }

    at(0x1029f2u);
    const auto pending = gp[eax] + 0x16cu;
    const auto weapon_flags = r(state.memory, pending, 1);
    w(state.memory, state.observe, 0x1029f2u, pending, 1, flags.logic(weapon_flags & 0xfeu, 1));
    gp[edi] = pop_at(0x1029f9u);
    gp[ebp] = pop_at(0x1029fau);
    gp[ebx] = pop_at(0x1029fbu);
    (void)pop_at(0x1029fcu);
    gp[esp] += 4u;
}

} // namespace halo2::native_projectile_pending_shots
