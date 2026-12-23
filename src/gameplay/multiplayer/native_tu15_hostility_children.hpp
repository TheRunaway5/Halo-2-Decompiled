#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_hostility_relation.hpp"

namespace halo2::native_hostility_children {
using namespace native_object_tick_detail::boundary;

// C1E90 takes a signed bit index in EDX and a word-vector address on the stack.
template<bool LiteralCallbacks, class State>
void alliance_bit(State &state) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.at(0xc1e90u); g[ecx] = g[edx];
    p.at(0xc1e92u); g[ecx] = flags.logic(g[ecx] & 31u, 4);
    p.at(0xc1e95u); g[eax] = 1u;
    p.at(0xc1e9au); g[eax] = flags.shift(g[eax], g[ecx] & 0xffu, 4);
    g[ecx] = p.read(0xc1e9cu, g[esp] + 4u, 4);
    p.at(0xc1ea0u); g[edx] = flags.right(g[edx], 5u, 4, true);
    const auto word = p.read(0xc1ea3u, g[ecx] + 4u * g[edx], 4);
    g[eax] = flags.logic(g[eax] & word, 4);
    p.at(0xc1ea6u); g[eax] = flags.minus(0u, g[eax], 4);
    p.at(0xc1ea8u); g[eax] = flags.borrow(g[eax], g[eax], 4);
    p.at(0xc1eaau); g[eax] = flags.minus(0u, g[eax], 4);
    p.ret(0xc1eacu, 4u);
}

// 160A60 passes the existing caller frame to the selected engine method.
template<bool LiteralCallbacks, class State, class Tail>
void engine_dispatch(State &state, Tail tail) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[ecx] = p.read(0x160a60u, 0x4f63b8u, 4);
    g[edx] = p.read(0x160a66u, g[ecx] + 0xc14u, 4);
    g[ecx] = p.read(0x160a6cu, 0x56dfa0u + 4u * g[edx], 4);
    p.at(0x160a73u); set_low_byte(g[eax], p.flags.logic(0u, 1));
    p.at(0x160a75u); p.test32(g[ecx]);
    p.at(0x160a77u);
    if (p.flags.zf) {
        p.ret(0x160a7eu, 8u);
        return;
    }
    g[eax] = p.read(0x160a79u, g[ecx], 4);
    const auto method = p.read(0x160a7bu, g[eax] + 0x6cu, 4);
    if (native_frame_hostility_relation::transfer_tail(p, method)) return;
    tail(state, method);
}

template<bool LiteralCallbacks, class State>
void default_relationship(State &state) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto first = p.read(0x25bc70u, g[esp] + 4u, 2);
    g[ecx] = (g[ecx] & 0xffff0000u) | first;
    p.at(0x25bc75u); g[eax] = p.flags.logic(0u, 4);
    const auto second = p.read(0x25bc77u, g[esp] + 8u, 2);
    p.flags.minus(g[ecx] & 0xffffu, second, 2);
    p.at(0x25bc7cu); set_low_byte(g[eax], !p.flags.zf);
    p.ret(0x25bc7fu, 8u);
}

template<bool LiteralCallbacks, class State>
void juggernaut_relationship(State &state) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    g[ecx] = p.read(0x198680u, g[esp] + 4u, 4);
    p.push(0x198684u, g[ebx]);
    g[ebx] = p.read(0x198685u, g[esp] + 0xcu, 4);
    p.at(0x198689u); flags.minus(g[ecx] & 0xffffu, g[ebx] & 0xffffu, 2);
    p.at(0x19868cu);
    if (flags.zf) {
        p.at(0x19868eu); set_low_byte(g[eax], flags.logic(0u, 1));
        g[ebx] = p.pop(0x198690u);
        p.ret(0x198691u, 8u);
        return;
    }
    g[eax] = p.read(0x198694u, 0x51df9cu, 4);
    const auto teams = p.read(0x198699u, g[eax] + 2u, 2);
    g[eax] = (g[eax] & 0xffff0000u) | teams;
    p.at(0x19869du); flags.logic(g[eax] & 0xffffu, 2);
    p.at(0x1986a0u);
    if (flags.zf) {
        p.at(0x1986a2u); set_low_byte(g[eax], 1u);
        g[ebx] = p.pop(0x1986a4u);
        p.ret(0x1986a5u, 8u);
        return;
    }
    p.at(0x1986a8u); g[edx] = g[eax] & 0xffffu;
    p.at(0x1986abu); g[eax] = 1u;
    p.at(0x1986b0u); g[eax] = flags.shift(g[eax], g[ecx] & 0xffu, 4);
    p.push(0x1986b2u, g[esi]);
    p.at(0x1986b3u); set_low_byte(g[ecx], g[ebx]);
    p.at(0x1986b5u); g[esi] = 1u;
    p.at(0x1986bau); p.test32(g[edx] & g[eax]);
    p.at(0x1986bcu); set_low_byte(g[eax], !flags.zf);
    p.at(0x1986bfu); g[esi] = flags.shift(g[esi], g[ecx] & 0xffu, 4);
    p.at(0x1986c1u); p.test32(g[edx] & g[esi]);
    p.at(0x1986c3u); set_low_byte(g[ecx], !flags.zf);
    g[esi] = p.pop(0x1986c6u);
    p.at(0x1986c7u); set_low_byte(g[eax], flags.logic((g[eax] | g[ecx]) & 0xffu, 1));
    g[ebx] = p.pop(0x1986c9u);
    p.ret(0x1986cau, 8u);
}
} // namespace halo2::native_hostility_children
