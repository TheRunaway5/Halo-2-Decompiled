#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_session_recipient_iterator_detail {

using namespace native_object_tick_detail::boundary;

// The caller supplies a two-word cursor (mask and next slot), the session
// recipient table, and a stack argument for the returned row pointer.
template<class State>
void next_recipient(State &state) {
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto at = [&](std::uint32_t site) { state.instruction_literal(site); };
    auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    auto write = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };
    auto leave = [&](std::uint32_t site) {
        at(site);
        (void)state.pop();
        gp[esp] += 4u;
    };

    at(0x6a890u);
    gp[ecx] = read(gp[esi] + 4u);
    at(0x6a893u);
    state.set(eax, flags.logic(0, 1), 1, 0);
    at(0x6a895u);
    flags.logic(gp[ecx], 4);
    at(0x6a897u);
    if (flags.sf != flags.of) {
        leave(0x6a8d6u);
        return;
    }

    at(0x6a899u);
    native_two_bone_solve::push_word(state, 0x6a899u, gp[ebx]);
    at(0x6a89au);
    for (;;) {
        at(0x6a8a0u);
        gp[ecx] = read(gp[esi] + 4u);
        at(0x6a8a3u);
        flags.minus(gp[ecx], 15, 4);
        at(0x6a8a6u);
        if (flags.sf == flags.of)
            break;

        at(0x6a8a8u);
        gp[edx] = read(gp[edi] + 0x44u + 4u * gp[ecx]);
        at(0x6a8acu);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        at(0x6a8adu);
        flags.logic(gp[edx], 4);
        write(0x6a8afu, gp[esi] + 4u, gp[ecx]);
        at(0x6a8b2u);
        if (!flags.zf) {
            at(0x6a8b4u);
            state.set(ecx, read(gp[edx] + 2u, 1), 1, 0);
            at(0x6a8b7u);
            gp[ebx] = 1;
            at(0x6a8bcu);
            gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
            at(0x6a8beu);
            flags.logic(read(gp[esi]) & gp[ebx], 4);
            at(0x6a8c0u);
            if (!flags.zf) {
                at(0x6a8cdu);
                gp[eax] = read(gp[esp] + 8u);
                write(0x6a8d1u, gp[eax], gp[edx]);
                at(0x6a8d3u);
                state.set(eax, 1, 1, 0);
                break;
            }
        }

        // The cursor is caller-owned memory and is reread after each attempt.
        at(0x6a8c2u);
        gp[ecx] = read(gp[esi] + 4u);
        at(0x6a8c5u);
        flags.logic(gp[ecx], 4);
        at(0x6a8c7u);
        if (flags.sf != flags.of) {
            at(0x6a8c9u);
            gp[ebx] = state.pop();
            leave(0x6a8cau);
            return;
        }
    }

    at(0x6a8d5u);
    gp[ebx] = state.pop();
    leave(0x6a8d6u);
}

} // namespace halo2::native_session_recipient_iterator_detail
