#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_queue_startup_tu15 {

// 123450 initializes the source request bank and publishes the actual
// synchronization and worker handles returned by the platform owners.
template<class State, class Dispatch>
void start_queue(State &state, Dispatch &dispatch) {
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr Word nodes = 0x4ecc38u;
    constexpr Word record_size = 0x40u;
    constexpr Word node_count = 150u;
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto mark = [&](Word site) { state.instruction_literal(site); };
    const auto push = [&](Word site, Word value) {
        mark(site);
        state.push(site, value);
    };
    const auto store = [&](Word site, Word address, Word value) {
        mark(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };
    const auto call = [&](Word site, Word owner, Word resume) {
        push(site, resume);
        dispatch(state, owner, site);
    };

    push(0x123450u, gp[edi]);
    mark(0x123451u);
    gp[eax] = flags.logic(0u, 4);
    mark(0x123453u);
    gp[ecx] = node_count * record_size / sizeof(Word);
    mark(0x123458u);
    gp[edi] = nodes;
    const Word stride = state.other_flags & 0x400u ? 0xfffffffcu : 4u;
    do {
        store(0x12345du, gp[edi], gp[eax]);
        gp[edi] += stride;
    } while (--gp[ecx]);
    mark(0x12345fu);
    gp[eax] = nodes + 0x3cu;
    mark(0x123464u);
    gp[ecx] = flags.logic(0xffffffffu, 4);
    mark(0x123467u);
    gp[edi] = state.pop();
    for (Word index = 0; index < node_count; ++index) {
        mark(0x123468u);
        gp[edx] = gp[eax] + 4u;
        store(0x12346bu, gp[eax], gp[edx]);
        store(0x12346du, gp[eax] - 0x38u, gp[ecx]);
        mark(0x123470u);
        gp[eax] = flags.plus(gp[eax], record_size, 4);
        mark(0x123473u);
        flags.minus(gp[eax], nodes + node_count * record_size + 0x3cu, 4);
        mark(0x123478u);
    }

    push(0x12347au, 0);
    push(0x12347cu, 0);
    push(0x12347eu, 0);
    store(0x123480u, 0x4ef1b4u, 0);
    store(0x12348au, 0x4ef1b8u, nodes);
    store(0x123494u, 0x4ef1bcu, 0);
    call(0x12349eu, 0x2e02eau, 0x1234a3u);
    push(0x1234a3u, 0);
    push(0x1234a5u, 0);
    push(0x1234a7u, 0);
    store(0x1234a9u, 0x4ecc28u, gp[eax]);
    call(0x1234aeu, 0x2e02eau, 0x1234b3u);
    push(0x1234b3u, 0);
    push(0x1234b5u, node_count);
    push(0x1234bau, 0);
    push(0x1234bcu, 0);
    store(0x1234beu, 0x4ecc2cu, gp[eax]);
    call(0x1234c3u, 0x2e0269u, 0x1234c8u);

    push(0x1234c8u, 0);
    push(0x1234cau, 0);
    push(0x1234ccu, 0);
    push(0x1234ceu, 0x1235f0u);
    push(0x1234d3u, 0x4000u);
    push(0x1234d8u, 0);
    store(0x1234dau, 0x4ecc30u, gp[eax]);
    store(0x1234dfu, 0x50eba0u, 0);
    store(0x1234e9u, 0x50eba4u, 0x506ba0u);
    store(0x1234f3u, 0x50eba8u, 0x8000u);
    call(0x1234fdu, 0x2dc0b6u, 0x123502u);
    push(0x123502u, 1);
    push(0x123504u, gp[eax]);
    store(0x123505u, 0x4ecc24u, gp[eax]);
    call(0x12350au, 0x2dbea6u, 0x12350fu);
    mark(0x12350fu);
    state.pop();
}

} // namespace halo2::native_campaign_cache_queue_startup_tu15
