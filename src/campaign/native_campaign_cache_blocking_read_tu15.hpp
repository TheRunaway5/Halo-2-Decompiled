#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_blocking_read_tu15 {

// 125870 submits a cache read and yields until the request publishes its
// completion byte. Dispatch owns the real read and yield services, including
// the two output locations in the original caller's frame.
template<class State, class Dispatch>
void read_blocking(State &state, Dispatch &dispatch) {
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    auto &gp = state.gp;
    auto &flags = state.flags;
    const Word count_address = gp[esp] - 4u;
    const Word completion_address = gp[esp] + 8u;
    const auto push = [&](Word site, Word value) {
        state.instruction_literal(site);
        state.push(site, value);
    };
    const auto read = [&](Word address, unsigned width) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto complete = [&](Word load_site, Word test_site, Word branch_site) {
        state.instruction_literal(load_site);
        state.set(eax, read(completion_address, 1), 1, 0);
        state.instruction_literal(test_site);
        flags.logic(state.reg(eax, 1), 1);
        state.instruction_literal(branch_site);
        return !flags.zf;
    };

    push(0x125870u, gp[ecx]);
    push(0x125871u, gp[ebx]);
    push(0x125872u, 6u);
    push(0x125874u, 2u);
    state.instruction_literal(0x125876u);
    gp[eax] = completion_address;
    push(0x12587au, gp[eax]);
    state.instruction_literal(0x12587bu);
    gp[ecx] = count_address;
    push(0x12587fu, gp[ecx]);
    state.instruction_literal(0x125880u);
    gp[ecx] = read(completion_address, 4);
    push(0x125884u, gp[edx]);
    push(0x125885u, gp[esi]);
    state.instruction_literal(0x125886u);
    state.set(ebx, flags.logic(0, 1), 1, 0);
    push(0x125888u, 0x12588du);
    dispatch(state, 0x1a3b70u, 0x125888u);

    if (!complete(0x12588du, 0x125891u, 0x125893u) &&
        !complete(0x125895u, 0x125899u, 0x12589bu)) {
        state.instruction_literal(0x12589du);
        do {
            push(0x1258a0u, 0x1258a5u);
            dispatch(state, 0x2dbf74u, 0x1258a0u);
        } while (!complete(0x1258a5u, 0x1258a9u, 0x1258abu));
    }

    state.instruction_literal(0x1258adu);
    flags.minus(read(count_address, 4), gp[esi], 4);
    state.instruction_literal(0x1258b1u);
    state.set(eax, 1u, 1, 0);
    state.instruction_literal(0x1258b3u);
    if (!flags.zf) {
        state.instruction_literal(0x1258b5u);
        state.set(eax, state.reg(ebx, 1), 1, 0);
    }
    state.instruction_literal(0x1258b7u);
    gp[ebx] = state.pop();
    state.instruction_literal(0x1258b8u);
    gp[ecx] = state.pop();
    state.instruction_literal(0x1258b9u);
    state.pop();
    gp[esp] += 8u;
}

} // namespace halo2::native_campaign_cache_blocking_read_tu15
