#pragma once

#include "physics/runtime/native_tu15_frame_body_query.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_tu15_placement_request {

template<bool Routed = false, class State, class Lookup>
void initialize(State &state, Lookup lookup) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::u;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr std::uint32_t absent = 0xffffffffu;
    auto &g = state.gp;
    auto &flags = state.flags;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    };
    auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    };
    const auto request = g[esi];
    g[edx] = read(0xb9960u, 0x474d08u);
    push(0xb9966u, g[ebx]);
    at(0xb9967u); g[eax] = flags.logic(0u, 4);
    state.xmm[0] = _mm_set_ss(f(read(0xb9969u, 0x46a0d0u)));
    push(0xb9971u, g[ebp]);
    g[ebp] = read(0xb9972u, g[esp] + 0x10u);
    push(0xb9976u, g[edi]);
    at(0xb9977u); g[ecx] = 0x31u;
    at(0xb997cu); g[edi] = request;
    at(0xb997eu);
    // REP STOSD reports the same address for each iteration and the empty exit.
    while (g[ecx] != 0u) {
        w(state.memory, state.observe, 0xb997eu, g[edi], 4, g[eax]);
        g[edi] += state.other_flags & 0x400u ? -4u : 4u;
        --g[ecx];
        at(0xb997eu);
    }

    g[eax] = read(0xb9980u, g[esp] + 0x10u);
    store(0xb9984u, request, g[eax]);
    at(0xb9986u); g[edi] = flags.logic(0u, 4);
    store(0xb9988u, request + 0xcu, g[edi]);
    store(0xb998bu, request + 0x18u, g[edi]);

    // The game's forward and up defaults are the shared authored vectors.
    g[eax] = read(0xb998eu, g[edx]);
    at(0xb9990u); g[ecx] = request + 0x28u;
    store(0xb9993u, g[ecx], g[eax]);
    g[eax] = read(0xb9995u, g[edx] + 4u);
    store(0xb9998u, g[ecx] + 4u, g[eax]);
    g[edx] = read(0xb999bu, g[edx] + 8u);
    store(0xb999eu, g[ecx] + 8u, g[edx]);
    g[ecx] = read(0xb99a1u, 0x474d10u);
    g[edx] = read(0xb99a7u, g[ecx]);
    at(0xb99a9u); g[eax] = request + 0x34u;
    store(0xb99acu, g[eax], g[edx]);
    g[edx] = read(0xb99aeu, g[ecx] + 4u);
    store(0xb99b1u, g[eax] + 4u, g[edx]);
    g[ecx] = read(0xb99b4u, g[ecx] + 8u);
    store(0xb99b7u, g[eax] + 8u, g[ecx]);

    at(0xb99bau); g[ebx] = flags.logic(absent, 4);
    store(0xb99bdu, request + 0x58u, u(_mm_cvtss_f32(state.xmm[0])));
    store(0xb99c2u, request + 0x74u, g[edi]);
    store(0xb99c5u, request + 0xb4u, g[ebx], 2);
    push(0xb99ccu, g[ebx]);
    at(0xb99cdu); g[eax] = g[ebp];
    store(0xb99cfu, request + 0x14u, 0u, 1);
    push(0xb99d3u, 0xb99d8u);
    if constexpr (Routed) {
        if (!native_frame_body_query::after_call<0xb99d3u>(state, g[ebp], absent)) lookup(state);
    } else {
        lookup(state);
    }

    at(0xb99d8u); flags.minus(g[eax], g[edi], 4);
    store(0xb99dau, request + 0x64u, g[ebx]);
    store(0xb99ddu, request + 0x5cu, g[ebx]);
    at(0xb99e0u);
    if (!flags.zf) {
        g[ecx] = read(0xb99e2u, request + 0x18u);
        store(0xb99e5u, request + 0x60u, g[ebp]);
        state.set(edx, read(0xb99e8u, g[eax] + 0xc0u, 1), 1);
        at(0xb99eeu); state.set(edx, flags.right(state.reg(edx, 1), 2u, 1, false), 1);
        at(0xb99f1u); flags.logic(g[edx] & 1u, 1);
        at(0xb99f4u);
        if (flags.zf) {
            at(0xb99fbu); g[ecx] = flags.logic(g[ecx] & ~0x20u, 4);
        } else {
            at(0xb99f6u); g[ecx] = flags.logic(g[ecx] | 0x20u, 4);
            at(0xb99f9u);
        }
        store(0xb99feu, request + 0x18u, g[ecx]);
        state.set(ecx, read(0xb9a01u, g[eax] + 0xaau, 1), 1);
        at(0xb9a07u); g[edx] = 1u;
        at(0xb9a0cu); g[edx] = flags.shift(1u, state.reg(ecx, 1), 4);
        at(0xb9a0eu); flags.logic(g[edx] & 3u, 1);
        at(0xb9a11u);
        if (!flags.zf) {
            g[ecx] = read(0xb9a13u, g[eax] + 0x13cu);
            store(0xb9a19u, request + 0x5cu, g[ecx]);
            g[edx] = std::int16_t(read(0xb9a1cu, g[eax] + 0x138u, 2));
            store(0xb9a23u, request + 0x64u, g[edx]);
            at(0xb9a26u);
        }
    } else {
        store(0xb9a28u, request + 0x60u, g[ebx]);
    }

    const auto location = read(0xb9a2bu, g[esp] + 0x18u);
    g[eax] = location;
    at(0xb9a2fu); flags.logic(location, 4);
    at(0xb9a31u);
    if (location) {
        g[edx] = read(0xb9a33u, location);
        at(0xb9a35u); g[ecx] = request + 0x68u;
        store(0xb9a38u, g[ecx], g[edx]);
        g[edx] = read(0xb9a3au, location + 4u);
        store(0xb9a3du, g[ecx] + 4u, g[edx]);
        g[eax] = read(0xb9a40u, location + 8u);
        store(0xb9a43u, g[ecx] + 8u, g[eax]);
        at(0xb9a46u);
    } else {
        store(0xb9a48u, request + 0x6cu, g[ebx]);
        store(0xb9a4bu, request + 0x68u, g[ebx]);
        store(0xb9a4eu, request + 0x70u, g[ebx], 2);
    }
    at(0xb9a52u); g[edi] = state.pop();
    store(0xb9a53u, request + 0xau, g[ebx], 1);
    store(0xb9a56u, request + 0xbu, g[ebx], 1);
    store(0xb9a59u, request + 8u, g[ebx], 2);
    store(0xb9a5du, request + 4u, g[ebx]);
    at(0xb9a60u); g[ebp] = state.pop();
    store(0xb9a61u, request + 0x10u, g[ebx]);
    store(0xb9a64u, request + 0xb8u, 0u, 1);
    at(0xb9a6bu); g[ebx] = state.pop();
    at(0xb9a6cu); state.pop(); g[esp] += 12u;
}

} // namespace halo2::native_tu15_placement_request
