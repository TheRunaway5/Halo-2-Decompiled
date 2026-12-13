#pragma once

#include "physics/runtime/native_tu15_crt_exit.hpp"

namespace halo2::native_tu15_crt_descriptor {
using namespace native_tu15_crt_exit;

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void dos_errno_address(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.call_routed(route, pc(0x32f1eeu), pc(0x32f1f3u), pc(0x330179u));
    p.at(pc(0x32f1f3u)); p.gp[eax] = p.flags.plus(p.gp[eax], 0xcu, 4);
    p.ret(pc(0x32f1f6u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void map_dos_error(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x46e8f8u, 0x469838u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x32f1f7u), g[esi]);
    p.call_routed(route, pc(0x32f1f8u), pc(0x32f1fdu), pc(0x330179u));
    g[ecx] = p.read(pc(0x32f1fdu), g[esp] + 8u, 4);
    p.store(pc(0x32f201u), g[eax] + 0xcu, 4, g[ecx]);
    p.at(pc(0x32f204u)); g[esi] = flags.logic(0, 4);
    do {
        flags.minus(g[ecx], p.read(pc(0x32f206u), table + g[esi] * 8u, 4), 4);
        p.at(pc(0x32f20du));
        if (flags.zf) {
            p.call_routed(route, pc(0x32f22du), pc(0x32f232u), pc(0x330179u));
            g[ecx] = p.read(pc(0x32f232u), table + g[esi] * 8u + 4u, 4);
            p.store(pc(0x32f239u), g[eax] + 8u, 4, g[ecx]);
            g[esi] = p.pop(pc(0x32f23cu));
            p.ret(pc(0x32f23du), 0);
            return;
        }
        p.at(pc(0x32f20fu)); g[esi] = flags.increment(g[esi], 4, false);
        p.at(pc(0x32f210u)); flags.minus(g[esi], 0x2du, 4);
        p.at(pc(0x32f213u));
    } while (flags.cf);
    p.at(pc(0x32f215u)); flags.minus(g[ecx], 0x13u, 4);
    p.at(pc(0x32f218u));
    if (!flags.cf) {
        p.at(pc(0x32f21au)); flags.minus(g[ecx], 0x24u, 4);
        p.at(pc(0x32f21du));
        if (flags.cf || flags.zf) {
            p.call_routed(route, pc(0x32f21fu), pc(0x32f224u), pc(0x330179u));
            p.store(pc(0x32f224u), g[eax] + 8u, 4, 0xdu);
            g[esi] = p.pop(pc(0x32f22bu));
            p.ret(pc(0x32f22cu), 0);
            return;
        }
    }
    p.at(pc(0x32f23eu)); flags.minus(g[ecx], 0xbcu, 4);
    p.at(pc(0x32f244u));
    if (!flags.cf) {
        p.at(pc(0x32f246u)); flags.minus(g[ecx], 0xcau, 4);
        p.at(pc(0x32f24cu));
        if (flags.cf || flags.zf) {
            p.call_routed(route, pc(0x32f24eu), pc(0x32f253u), pc(0x330179u));
            p.store(pc(0x32f253u), g[eax] + 8u, 4, 8u);
            g[esi] = p.pop(pc(0x32f25au));
            p.ret(pc(0x32f25bu), 0);
            return;
        }
    }
    p.call_routed(route, pc(0x32f25cu), pc(0x32f261u), pc(0x330179u));
    p.store(pc(0x32f261u), g[eax] + 8u, 4, 0x16u);
    g[esi] = p.pop(pc(0x32f268u));
    p.ret(pc(0x32f269u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void get_thread_last_error(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[eax] = p.read(pc(0x2dbc2eu), state.fs_base + 0x24u, 1);
    p.at(pc(0x2dbc36u)); p.flags.minus(g[eax], 2u, 1);
    p.at(pc(0x2dbc38u));
    if (p.flags.cf) g[eax] = p.read(pc(0x2dbc3au), state.fs_base + 0x28u, 4);
    g[eax] = p.read(pc(0x2dbc40u), Address::data(0x48c920u, 0x487620u), 4);
    g[ecx] = p.read(pc(0x2dbc45u), state.fs_base + 4u, 4);
    g[eax] = p.read(pc(0x2dbc4cu), g[ecx] + g[eax] * 4u, 4);
    g[eax] = p.read(pc(0x2dbc4fu), g[eax] + 8u, 4);
    p.ret(pc(0x2dbc55u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void set_thread_last_status(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    push_word(p, pc(0x2dbc84u), g[esp] + 4u);
    call_cell(p, pc(0x2dbc88u), pc(0x2dbc8eu), Address::data(0x41b610u, 0x417b70u), route);
    p.at(pc(0x2dbc8eu)); g[edx] = g[eax];
    p.push(pc(0x2dbc90u), g[edx]);
    p.call_routed(route, pc(0x2dbc91u), pc(0x2dbc96u), pc(0x2dbc56u));
    p.at(pc(0x2dbc96u)); g[eax] = g[edx];
    p.ret(pc(0x2dbc98u), 4);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void close_file_handle(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    push_word(p, pc(0x2dbe2au), g[esp] + 4u);
    call_cell(p, pc(0x2dbe2eu), pc(0x2dbe34u), Address::data(0x41b624u, 0x417b84u), route);
    p.at(pc(0x2dbe34u)); p.flags.logic(g[eax], 4);
    p.at(pc(0x2dbe36u));
    if (p.flags.sf != p.flags.of) {
        p.push(pc(0x2dbe3du), g[eax]);
        p.call_routed(route, pc(0x2dbe3eu), pc(0x2dbe43u), pc(0x2dbc84u));
        p.at(pc(0x2dbe43u)); g[eax] = p.flags.logic(0, 4);
    } else {
        p.at(pc(0x2dbe38u)); g[eax] = p.flags.logic(0, 4);
        p.at(pc(0x2dbe3au)); g[eax] = p.flags.increment(g[eax], 4, false);
        p.at(pc(0x2dbe3bu));
    }
    p.ret(pc(0x2dbe45u), 4);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void commit_file_handle(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x2dc5a0u), g[ebp]);
    p.at(pc(0x2dc5a1u)); g[ebp] = g[esp];
    p.push(pc(0x2dc5a3u), g[ecx]);
    p.push(pc(0x2dc5a4u), g[ecx]);
    p.at(pc(0x2dc5a5u)); g[eax] = g[ebp] - 8u;
    p.push(pc(0x2dc5a8u), g[eax]);
    push_word(p, pc(0x2dc5a9u), g[ebp] + 8u);
    call_cell(p, pc(0x2dc5acu), pc(0x2dc5b2u), Address::data(0x41b6b0u, 0x417c10u), route);
    p.at(pc(0x2dc5b2u)); p.flags.logic(g[eax], 4);
    p.at(pc(0x2dc5b4u));
    if (p.flags.sf != p.flags.of) {
        p.push(pc(0x2dc5bbu), g[eax]);
        p.call_routed(route, pc(0x2dc5bcu), pc(0x2dc5c1u), pc(0x2dbc84u));
        p.at(pc(0x2dc5c1u)); g[eax] = p.flags.logic(0, 4);
    } else {
        p.at(pc(0x2dc5b6u)); g[eax] = p.flags.logic(0, 4);
        p.at(pc(0x2dc5b8u)); g[eax] = p.flags.increment(g[eax], 4, false);
        p.at(pc(0x2dc5b9u));
    }
    g[esp] = g[ebp];
    g[ebp] = p.pop(pc(0x2dc5c3u));
    p.ret(pc(0x2dc5c4u), 4);
}
} // namespace halo2::native_tu15_crt_descriptor
