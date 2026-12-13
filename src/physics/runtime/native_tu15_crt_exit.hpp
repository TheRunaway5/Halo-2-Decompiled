#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_crt_unwind.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_exit {
using namespace native_object_tick_detail::boundary;

template<class Frame>
void push_word(Frame &p, std::uint32_t pc, std::uint32_t address) {
    p.at(pc);
    p.s.push(pc, physics_step_detail::r(p.s.memory, address, 4));
}

template<class Frame, class Route>
void call_cell(Frame &p, std::uint32_t pc, std::uint32_t return_pc, std::uint32_t cell, Route route) {
    const auto target = p.read(pc, cell, 4);
    p.s.push(pc, return_pc);
    route(p.s, target, pc);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void debugger_output(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::debugger;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x33bdd9u), g[ebp]);
    p.at(pc(0x33bddau)); g[ebp] = g[esp];
    p.push(pc(0x33bddcu), g[ecx]);
    p.push(pc(0x33bdddu), g[ecx]);
    g[eax] = p.read(pc(0x33bddeu), g[ebp] + 8u, 4);
    p.store(pc(0x33bde1u), g[ebp] - 4u, 4, g[eax]);
    p.at(pc(0x33bde4u)); g[ecx] = g[eax] + 1u;
    do {
        const auto byte = p.read(pc(0x33bde7u), g[eax], 1);
        g[edx] = (g[edx] & 0xffffff00u) | byte;
        p.at(pc(0x33bde9u)); g[eax] = flags.increment(g[eax], 4, false);
        p.at(pc(0x33bdeau)); flags.logic(g[edx], 1);
        p.at(pc(0x33bdecu));
    } while (!flags.zf);
    p.at(pc(0x33bdeeu)); g[eax] = flags.minus(g[eax], g[ecx], 4);
    p.store(pc(0x33bdf0u), g[ebp] - 8u, 2, g[eax] & 0xffffu);
    g[eax] = p.read(pc(0x33bdf4u), g[ebp] - 8u, 4);
    p.at(pc(0x33bdf7u)); g[eax] = flags.increment(g[eax], 4, false);
    p.store(pc(0x33bdf8u), g[ebp] - 6u, 2, g[eax] & 0xffffu);
    p.at(pc(0x33bdfcu)); g[ecx] = g[ebp] - 8u;
    p.at(pc(0x33bdffu)); g[eax] = 1u;
    // The platform interrupt owns both debugger continuations and the
    // eventual return. No CALL return word precedes INT 2D in this frame.
    p.at(pc(0x33be04u));
    state.required(pc(0x33be04u), pc(0x33be04u), true);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void report_message(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    constexpr std::uint32_t table = Address::data(0x46ed60u, 0x469ca0u);
    g[ecx] = p.read(pc(0x332335u), g[esp] + 4u, 4);
    p.at(pc(0x332339u)); g[eax] = flags.logic(0, 4);
    do {
        flags.minus(g[ecx], p.read(pc(0x33233bu), table + g[eax] * 8u, 4), 4);
        p.at(pc(0x332342u));
        if (flags.zf) break;
        p.at(pc(0x332344u)); g[eax] = flags.increment(g[eax], 4, false);
        p.at(pc(0x332345u)); flags.minus(g[eax], 0x13u, 4);
        p.at(pc(0x332348u));
    } while (flags.cf);
    p.at(pc(0x33234au)); g[eax] = flags.shift(g[eax], 3u, 4);
    flags.minus(g[ecx], p.read(pc(0x33234du), table + g[eax], 4), 4);
    p.at(pc(0x332353u));
    if (flags.zf) {
        push_word(p, pc(0x332355u), table + 4u + g[eax]);
        p.call(pc(0x33235bu), pc(0x332360u), Address::debugger(0x33bdd9u), debugger_output<Literal, Image, State>);
    }
    p.ret(pc(0x332360u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void report_banner(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x332361u), 0xfcu);
    p.call(pc(0x332366u), pc(0x33236bu), pc(0x332335u), report_message<Literal, Image, State>);
    g[eax] = p.read(pc(0x33236bu), Address::data(0x48d700u, 0x488400u), 4);
    p.at(pc(0x332370u)); p.flags.logic(g[eax], 4);
    g[ecx] = p.pop(pc(0x332372u));
    p.at(pc(0x332373u));
    if (!p.flags.zf) {
        p.push(pc(0x332375u), pc(0x332377u));
        route(state, g[eax], pc(0x332375u));
    }
    p.push(pc(0x332377u), 0xffu);
    p.call(pc(0x33237cu), pc(0x332381u), pc(0x332335u), report_message<Literal, Image, State>);
    g[ecx] = p.pop(pc(0x332381u));
    p.ret(pc(0x332382u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void release_lock(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.at(pc(0x330bdeu));
    p.gp[eax] = physics_step_detail::r(state.memory, p.gp[esp] + 4u);
    p.at(pc(0x330be2u));
    const auto slot = Address::data(0x46eb40u, 0x469a80u) + p.gp[eax] * 8u;
    native_crt_stack::push(state, pc(0x330be2u), physics_step_detail::r(state.memory, slot));
    const auto target = p.read(pc(0x330be9u), Address::data(0x41b67cu, 0x417bdcu), 4);
    native_crt_stack::push(state, pc(0x330be9u), pc(0x330befu));
    route(state, target, pc(0x330be9u));
    p.ret(pc(0x330befu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void release_heap_lock(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(pc(0x32ede0u), 4u);
    p.call(pc(0x32ede2u), pc(0x32ede7u), pc(0x330bdeu),
           [&](auto &child) { release_lock<Literal, Image>(child, route); });
    p.gp[ecx] = p.pop(pc(0x32ede7u));
    p.ret(pc(0x32ede8u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         bool RouteLockRelease = false, class State, class Route>
void free_crt_block(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x32ed91u), 0xcu);
    p.push(pc(0x32ed93u), Address::data(0x41f938u, 0x41bec8u));
    p.call_routed(route, pc(0x32ed98u), pc(0x32ed9du), pc(0x32a6e4u));
    p.at(pc(0x32ed9du)); g[esi] = flags.logic(0, 4);
    p.at(pc(0x32ed9fu));
    flags.minus(physics_step_detail::r(state.memory, g[ebp] + 8u, 4), g[esi], 4);
    p.at(pc(0x32eda2u));
    if (!flags.zf) {
        flags.minus(p.read(pc(0x32eda4u), Address::data(0x573720u, 0x56b800u), 4), 3u, 4);
        p.at(pc(0x32edabu));
        bool release = true;
        if (flags.zf) {
            p.push(pc(0x32edadu), 4u);
            p.call_routed(route, pc(0x32edafu), pc(0x32edb4u), pc(0x330c90u));
            g[ecx] = p.pop(pc(0x32edb4u));
            p.at(pc(0x32edb5u));
            physics_step_detail::w(state.memory, state.observe, pc(0x32edb5u), g[ebp] - 4u, 4, g[esi]);
            p.at(pc(0x32edb8u));
            physics_step_detail::w(state.memory, state.observe, pc(0x32edb8u), g[ebp] - 0x1cu, 4, g[esi]);
            p.at(pc(0x32edbbu));
            (void)physics_step_detail::r(state.memory, g[ebp] - 4u, 4);
            physics_step_detail::w(state.memory, state.observe, pc(0x32edbbu), g[ebp] - 4u, 4,
                                   flags.logic(0xffffffffu, 4));
            if constexpr (RouteLockRelease)
                p.call_routed(route, pc(0x32edbfu), pc(0x32edc4u), pc(0x32ede0u));
            else
                p.call(pc(0x32edbfu), pc(0x32edc4u), pc(0x32ede0u),
                       [&](auto &child) { release_heap_lock<Literal, Image>(child, route); });
            p.at(pc(0x32edc4u));
            flags.minus(physics_step_detail::r(state.memory, g[ebp] - 0x1cu, 4), g[esi], 4);
            p.at(pc(0x32edc7u));
            release = flags.zf;
        }
        if (release) {
            p.at(pc(0x32edc9u));
            state.push(pc(0x32edc9u), physics_step_detail::r(state.memory, g[ebp] + 8u, 4));
            p.at(pc(0x32edccu));
            state.push(pc(0x32edccu), g[esi]);
            p.call_routed(route, pc(0x32edcdu), pc(0x32edd2u), Address::xapi(0x2db419u));
            p.at(pc(0x32edd2u));
            state.push(pc(0x32edd2u), g[eax]);
            p.call_routed(route, pc(0x32edd3u), pc(0x32edd8u), Address::xapi(0x2db402u));
        }
    }
    p.call_routed(route, pc(0x32edd8u), pc(0x32edddu), pc(0x32a71fu));
    p.ret(pc(0x32edddu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void tail_free_crt_block(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.at(pc(0x32b479u));
    route(state, pc(0x32ed91u), pc(0x32b479u), true);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void free_heap_allocation(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    push_word(p, pc(0x2db402u), p.gp[esp] + 0xcu);
    push_word(p, pc(0x2db406u), p.gp[esp] + 0xcu);
    push_word(p, pc(0x2db40au), p.gp[esp] + 0xcu);
    p.call_routed(route, pc(0x2db40eu), pc(0x2db413u), pc(0x2dee89u));
    p.at(pc(0x2db413u)); p.gp[eax] &= 0xffu;
    p.ret(pc(0x2db416u), 0xcu);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void set_thread_last_error(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[eax] = p.read(pc(0x2dbc56u), state.fs_base + 0x24u, 1);
    p.at(pc(0x2dbc5eu)); p.flags.minus(g[eax], 2u, 1);
    p.at(pc(0x2dbc60u));
    if (p.flags.cf) g[eax] = p.read(pc(0x2dbc62u), state.fs_base + 0x28u, 4);
    g[ecx] = p.read(pc(0x2dbc68u), state.fs_base + 4u, 4);
    g[eax] = p.read(pc(0x2dbc6fu), Address::data(0x48c920u, 0x487620u), 4);
    g[eax] = p.read(pc(0x2dbc74u), g[ecx] + g[eax] * 4u, 4);
    g[ecx] = p.read(pc(0x2dbc77u), g[esp] + 4u, 4);
    p.store(pc(0x2dbc7bu), g[eax] + 8u, 4, g[ecx]);
    p.ret(pc(0x2dbc81u), 4);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void exchange_exception_filter(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[ecx] = p.read(pc(0x2dbf87u), g[esp] + 4u, 4);
    g[eax] = p.read(pc(0x2dbf8bu), Address::data(0x56ee14u, 0x566ef4u), 4);
    p.store(pc(0x2dbf90u), Address::data(0x56ee14u, 0x566ef4u), 4, g[ecx]);
    p.ret(pc(0x2dbf96u), 4);
}

template<bool Literal, class State>
void install_exception_filter(State &state) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(0x332256u, 0x332210u);
    p.call(0x33225bu, 0x332260u, 0x2dbf87u,
           exchange_exception_filter<Literal, SourcePhysicsContactImage::TitleUpdate15, State>);
    p.store(0x332260u, 0x48d6fcu, 4, p.gp[eax]);
    p.at(0x332265u); p.gp[eax] = p.flags.logic(0, 4);
    p.ret(0x332267u, 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void restore_exception_filter(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    push_word(p, pc(0x332268u), Address::data(0x48d6fcu, 0x4883fcu));
    p.call(pc(0x33226eu), pc(0x332273u), Address::xapi(0x2dbf87u), exchange_exception_filter<Literal, Image, State>);
    p.ret(pc(0x332273u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void acquire_lock(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[eax] = p.read(pc(0x330c90u), g[esp] + 4u, 4);
    p.push(pc(0x330c94u), g[esi]);
    p.at(pc(0x330c95u)); g[esi] = Address::data(0x46eb40u, 0x469a80u) + g[eax] * 8u;
    p.flags.minus(p.read(pc(0x330c9cu), g[esi], 4), 0u, 4);
    p.at(pc(0x330c9fu));
    if (p.flags.zf) {
        p.push(pc(0x330ca1u), g[eax]);
        p.push(pc(0x330ca2u), pc(0x330ca7u));
        route(state, pc(0x330bf0u), pc(0x330ca2u));
        p.at(pc(0x330ca7u)); p.flags.logic(g[eax], 4);
        g[ecx] = p.pop(pc(0x330ca9u));
        p.at(pc(0x330caau));
        if (p.flags.zf) {
            p.push(pc(0x330cacu), 0x11u);
            p.push(pc(0x330caeu), pc(0x330cb3u));
            route(state, pc(0x32ed75u), pc(0x330caeu));
            g[ecx] = p.pop(pc(0x330cb3u));
        }
    }
    push_word(p, pc(0x330cb4u), g[esi]);
    call_cell(p, pc(0x330cb6u), pc(0x330cbcu), Address::data(0x41b680u, 0x417be0u), route);
    g[esi] = p.pop(pc(0x330cbcu));
    p.ret(pc(0x330cbdu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void initialize_critical_section(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    push_word(p, pc(0x33273fu), p.gp[esp] + 4u);
    call_cell(p, pc(0x332743u), pc(0x332749u), Address::data(0x41b6dcu, 0x417c3cu), route);
    p.at(pc(0x332749u)); p.gp[eax] = p.flags.logic(0, 4);
    p.at(pc(0x33274bu)); p.gp[eax] = p.flags.increment(p.gp[eax], 4, false);
    p.ret(pc(0x33274cu), 8);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class Frame, class Route>
void finish_lock_initialization(Frame &p, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    const auto level = p.gp[ebp] - 4u;
    (void)p.read(pc(0x3327a6u), level, 4);
    physics_step_detail::w(p.s.memory, p.s.observe, pc(0x3327a6u), level, 4, p.flags.logic(0xffffffffu, 4));
    p.call_routed(route, pc(0x3327aau), pc(0x3327afu), pc(0x32a71fu));
    p.ret(pc(0x3327afu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void capture_lock_exception(State &state) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[eax] = p.read(pc(0x332783u), g[ebp] - 0x14u, 4);
    g[eax] = p.read(pc(0x332786u), g[eax], 4);
    g[eax] = p.read(pc(0x332788u), g[eax], 4);
    p.store(pc(0x33278au), g[ebp] - 0x1cu, 4, g[eax]);
    p.at(pc(0x33278du)); g[eax] = p.flags.logic(0, 4);
    p.at(pc(0x33278fu)); g[eax] = p.flags.increment(g[eax], 4, false);
    p.ret(pc(0x332790u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void finish_failed_lock_initialization(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[esp] = p.read(pc(0x332791u), g[ebp] - 0x18u, 4);
    p.flags.minus(p.read(pc(0x332794u), g[ebp] - 0x1cu, 4), 0xc0000017u, 4);
    p.at(pc(0x33279bu));
    if (p.flags.zf) {
        p.push(pc(0x33279du), 8u);
        p.call_routed(route, pc(0x33279fu), pc(0x3327a4u), Address::xapi(0x2dbc56u));
    }
    p.at(pc(0x3327a4u)); g[eax] = p.flags.logic(0, 4);
    finish_lock_initialization<Image>(p, route);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void initialize_lock_record(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    constexpr std::uint32_t initializer = Address::data(0x48d704u, 0x488404u);
    p.push(pc(0x33274fu), 0x10u);
    p.push(pc(0x332751u), Address::data(0x420690u, 0x41cc20u));
    p.call_routed(route, pc(0x332756u), pc(0x33275bu), pc(0x32a6e4u));
    flags.minus(p.read(pc(0x33275bu), initializer, 4), 0u, 4);
    p.at(pc(0x332762u));
    if (flags.zf) p.store(pc(0x332764u), initializer, 4, pc(0x33273fu));
    (void)p.read(pc(0x33276eu), g[ebp] - 4u, 4);
    physics_step_detail::w(state.memory, state.observe, pc(0x33276eu), g[ebp] - 4u, 4, flags.logic(0, 4));
    push_word(p, pc(0x332772u), g[ebp] + 0xcu);
    push_word(p, pc(0x332775u), g[ebp] + 8u);
    call_cell(p, pc(0x332778u), pc(0x33277eu), initializer, route);
    p.store(pc(0x33277eu), g[ebp] - 0x20u, 4, g[eax]);
    p.at(pc(0x332781u));
    finish_lock_initialization<Image>(p, route);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void initialize_static_locks(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto finish = [&] {
        g[edi] = p.pop(pc(0x330ba6u));
        g[esi] = p.pop(pc(0x330ba7u));
        p.ret(pc(0x330ba8u), 0);
    };
    p.push(pc(0x330b6cu), g[esi]);
    p.push(pc(0x330b6du), g[edi]);
    p.at(pc(0x330b6eu)); g[esi] = flags.logic(0, 4);
    p.at(pc(0x330b70u)); g[edi] = Address::data(0x48d570u, 0x488270u);
    do {
        const auto slot = Address::data(0x46eb40u, 0x469a80u) + g[esi] * 8u;
        flags.minus(p.read(pc(0x330b75u), slot + 4u, 4), 1u, 4);
        p.at(pc(0x330b7du));
        if (flags.zf) {
            p.at(pc(0x330b7fu)); g[eax] = slot;
            p.store(pc(0x330b86u), g[eax], 4, g[edi]);
            p.push(pc(0x330b88u), 0xfa0u);
            push_word(p, pc(0x330b8du), g[eax]);
            p.at(pc(0x330b8fu)); g[edi] = flags.plus(g[edi], 0x1cu, 4);
            p.call_routed(route, pc(0x330b92u), pc(0x330b97u), pc(0x33274fu));
            p.at(pc(0x330b97u)); flags.logic(g[eax], 4);
            g[ecx] = p.pop(pc(0x330b99u));
            g[ecx] = p.pop(pc(0x330b9au));
            p.at(pc(0x330b9bu));
            if (flags.zf) {
                (void)p.read(pc(0x330ba9u), Address::data(0x46eb40u, 0x469a80u) + g[esi] * 8u, 4);
                physics_step_detail::w(state.memory, state.observe, pc(0x330ba9u), Address::data(0x46eb40u, 0x469a80u) + g[esi] * 8u,
                                       4, flags.logic(0, 4));
                p.at(pc(0x330bb1u)); g[eax] = flags.logic(0, 4);
                p.at(pc(0x330bb3u));
                finish();
                return;
            }
        }
        p.at(pc(0x330b9du)); g[esi] = flags.increment(g[esi], 4, false);
        p.at(pc(0x330b9eu)); flags.minus(g[esi], 0x24u, 4);
        p.at(pc(0x330ba1u));
    } while (flags.sf != flags.of);
    p.at(pc(0x330ba3u)); g[eax] = flags.logic(0, 4);
    p.at(pc(0x330ba5u)); g[eax] = flags.increment(g[eax], 4, false);
    finish();
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void release_initialization_lock(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(pc(0x330c87u), 10u);
    p.call_routed(route, pc(0x330c89u), pc(0x330c8eu), pc(0x330bdeu));
    p.gp[ecx] = p.pop(pc(0x330c8eu));
    p.ret(pc(0x330c8fu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void initialize_lazy_lock(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto finish = [&] {
        p.call_routed(route, pc(0x330c81u), pc(0x330c86u), pc(0x32a71fu));
        p.ret(pc(0x330c86u), 0);
    };
    const auto fail = [&] {
        p.at(pc(0x330c66u)); g[eax] = flags.logic(0, 4);
        p.at(pc(0x330c68u));
        finish();
    };
    p.push(pc(0x330bf0u), 8u);
    p.push(pc(0x330bf2u), Address::data(0x420200u, 0x41c790u));
    p.call_routed(route, pc(0x330bf7u), pc(0x330bfcu), pc(0x32a6e4u));
    g[esi] = p.read(pc(0x330bfcu), g[ebp] + 8u, 4);
    p.at(pc(0x330bffu)); g[esi] = Address::data(0x46eb40u, 0x469a80u) + g[esi] * 8u;
    p.at(pc(0x330c06u)); g[ebx] = flags.logic(0, 4);
    flags.minus(p.read(pc(0x330c08u), g[esi], 4), g[ebx], 4);
    p.at(pc(0x330c0au));
    if (flags.zf) {
        p.push(pc(0x330c0cu), 0x1cu);
        p.call_routed(route, pc(0x330c0eu), pc(0x330c13u), pc(0x32cf16u));
        g[ecx] = p.pop(pc(0x330c13u));
        p.at(pc(0x330c14u)); g[edi] = g[eax];
        p.at(pc(0x330c16u)); flags.minus(g[edi], g[ebx], 4);
        p.at(pc(0x330c18u));
        if (flags.zf) {
            p.call_routed(route, pc(0x330c1au), pc(0x330c1fu), pc(0x32f1e5u));
            p.store(pc(0x330c1fu), g[eax], 4, 0xcu);
            p.at(pc(0x330c25u));
            fail();
            return;
        }
        p.push(pc(0x330c27u), 10u);
        p.call_routed(route, pc(0x330c29u), pc(0x330c2eu), pc(0x330c90u));
        g[ecx] = p.pop(pc(0x330c2eu));
        p.store(pc(0x330c2fu), g[ebp] - 4u, 4, g[ebx]);
        flags.minus(p.read(pc(0x330c32u), g[esi], 4), g[ebx], 4);
        p.at(pc(0x330c34u));
        if (flags.zf) {
            p.push(pc(0x330c36u), 0xfa0u);
            p.push(pc(0x330c3bu), g[edi]);
            p.call_routed(route, pc(0x330c3cu), pc(0x330c41u), pc(0x33274fu));
            g[ecx] = p.pop(pc(0x330c41u));
            g[ecx] = p.pop(pc(0x330c42u));
            p.at(pc(0x330c43u)); flags.logic(g[eax], 4);
            p.at(pc(0x330c45u));
            if (flags.zf) {
                p.push(pc(0x330c47u), g[edi]);
                p.call_routed(route, pc(0x330c48u), pc(0x330c4du), pc(0x32ed91u));
                p.call_routed(route, pc(0x330c4du), pc(0x330c52u), pc(0x32f1e5u));
                p.store(pc(0x330c52u), g[eax], 4, 0xcu);
                p.push(pc(0x330c58u), 0xffffffffu);
                p.at(pc(0x330c5au)); g[eax] = g[ebp] - 0x10u;
                p.push(pc(0x330c5du), g[eax]);
                p.call_routed(route, pc(0x330c5eu), pc(0x330c63u), pc(0x32ad46u));
                p.at(pc(0x330c63u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
                fail();
                return;
            }
            p.store(pc(0x330c6au), g[esi], 4, g[edi]);
            p.at(pc(0x330c6cu));
        } else {
            p.push(pc(0x330c6eu), g[edi]);
            p.call_routed(route, pc(0x330c6fu), pc(0x330c74u), pc(0x32ed91u));
            g[ecx] = p.pop(pc(0x330c74u));
        }
        (void)p.read(pc(0x330c75u), g[ebp] - 4u, 4);
        physics_step_detail::w(state.memory, state.observe, pc(0x330c75u), g[ebp] - 4u, 4,
                               flags.logic(0xffffffffu, 4));
        p.call_routed(route, pc(0x330c79u), pc(0x330c7eu), pc(0x330c87u));
    }
    p.at(pc(0x330c7eu)); g[eax] = flags.logic(0, 4);
    p.at(pc(0x330c80u)); g[eax] = flags.increment(g[eax], 4, false);
    finish();
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, bool Unwinding = false,
         class State, class Route>
void finish_exit(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    if constexpr (Unwinding) {
        p.at(pc(0x32e49cu)); g[esi] = flags.logic(0, 4);
    }
    flags.minus(p.read(pc(0x32e49eu), g[ebp] + 0xcu, 4), g[esi], 4);
    p.at(pc(0x32e4a1u));
    if (!flags.zf) {
        p.push(pc(0x32e4a3u), 8u);
        p.call(pc(0x32e4a5u), pc(0x32e4aau), pc(0x330bdeu),
               [&](auto &child) { release_lock<Literal, Image>(child, route); });
        g[ecx] = p.pop(pc(0x32e4aau));
    }
    p.ret(pc(0x32e4abu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void exit_process(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto call = [&](std::uint32_t site, std::uint32_t target, std::uint32_t resume) {
        p.push(site, resume);
        route(state, target, site);
    };
    p.push(pc(0x32e3e8u), 0x10u);
    p.push(pc(0x32e3eau), Address::data(0x41f850u, 0x41bde0u));
    call(pc(0x32e3efu), pc(0x32a6e4u), pc(0x32e3f4u));
    p.push(pc(0x32e3f4u), 8u);
    call(pc(0x32e3f6u), pc(0x330c90u), pc(0x32e3fbu));
    g[ecx] = p.pop(pc(0x32e3fbu));
    p.at(pc(0x32e3fcu)); g[esi] = flags.logic(0, 4);
    p.store(pc(0x32e3feu), g[ebp] - 4u, 4, g[esi]);
    p.store(pc(0x32e401u), Address::data(0x48d528u, 0x488228u), 4, 1u);
    const auto exit_mode = p.read(pc(0x32e40bu), g[ebp] + 0xcu, 1);
    g[eax] = (g[eax] & 0xffffff00u) | exit_mode;
    p.store(pc(0x32e40eu), Address::data(0x48d524u, 0x488224u), 1, g[eax] & 0xffu);
    flags.minus(p.read(pc(0x32e413u), g[ebp] + 8u, 4), g[esi], 4);
    p.at(pc(0x32e416u));
    if (flags.zf) {
        flags.minus(p.read(pc(0x32e418u), Address::data(0x573850u, 0x56b930u), 4), g[esi], 4);
        p.at(pc(0x32e41eu));
        if (!flags.zf) {
            for (;;) {
                g[eax] = p.read(pc(0x32e420u), Address::data(0x57384cu, 0x56b92cu), 4);
                p.at(pc(0x32e425u)); g[eax] = flags.minus(g[eax], 4u, 4);
                p.store(pc(0x32e428u), Address::data(0x57384cu, 0x56b92cu), 4, g[eax]);
                flags.minus(g[eax], p.read(pc(0x32e42du), Address::data(0x573850u, 0x56b930u), 4), 4);
                p.at(pc(0x32e433u));
                if (flags.cf) break;
                g[eax] = p.read(pc(0x32e435u), g[eax], 4);
                p.at(pc(0x32e437u)); flags.minus(g[eax], g[esi], 4);
                p.at(pc(0x32e439u));
                if (flags.zf) continue;
                call(pc(0x32e43bu), g[eax], pc(0x32e43du));
                p.at(pc(0x32e43du));
            }
        }
        p.store(pc(0x32e43fu), g[ebp] - 0x1cu, 4, Address::data(0x46dd98u, 0x468cd8u));
        for (;;) {
            const auto slot = g[ebp] - 0x1cu;
            flags.minus(p.read(pc(0x32e446u), slot, 4), Address::data(0x46dda0u, 0x468ce0u), 4);
            p.at(pc(0x32e44du));
            if (!flags.cf) break;
            g[eax] = p.read(pc(0x32e44fu), slot, 4);
            g[eax] = p.read(pc(0x32e452u), g[eax], 4);
            p.at(pc(0x32e454u)); flags.minus(g[eax], g[esi], 4);
            p.at(pc(0x32e456u));
            if (!flags.zf) call(pc(0x32e458u), g[eax], pc(0x32e45au));
            const auto cursor = p.read(pc(0x32e45au), slot, 4);
            physics_step_detail::w(state.memory, state.observe, pc(0x32e45au), slot, 4, flags.plus(cursor, 4u, 4));
            p.at(pc(0x32e45eu));
        }
    }
    p.store(pc(0x32e460u), g[ebp] - 0x20u, 4, Address::data(0x46dda4u, 0x468ce4u));
    for (;;) {
        const auto slot = g[ebp] - 0x20u;
        flags.minus(p.read(pc(0x32e467u), slot, 4), Address::data(0x46ddacu, 0x468cecu), 4);
        p.at(pc(0x32e46eu));
        if (!flags.cf) break;
        g[eax] = p.read(pc(0x32e470u), slot, 4);
        g[eax] = p.read(pc(0x32e473u), g[eax], 4);
        p.at(pc(0x32e475u)); flags.minus(g[eax], g[esi], 4);
        p.at(pc(0x32e477u));
        if (!flags.zf) call(pc(0x32e479u), g[eax], pc(0x32e47bu));
        const auto cursor = p.read(pc(0x32e47bu), slot, 4);
        physics_step_detail::w(state.memory, state.observe, pc(0x32e47bu), slot, 4, flags.plus(cursor, 4u, 4));
        p.at(pc(0x32e47fu));
    }
    (void)p.read(pc(0x32e481u), g[ebp] - 4u, 4);
    physics_step_detail::w(state.memory, state.observe, pc(0x32e481u), g[ebp] - 4u, 4,
                           flags.logic(0xffffffffu, 4));
    p.call(pc(0x32e485u), pc(0x32e48au), pc(0x32e49eu), [&](State &child) { finish_exit<Literal, Image>(child, route); });
    flags.minus(p.read(pc(0x32e48au), g[ebp] + 0xcu, 4), g[esi], 4);
    p.at(pc(0x32e48du));
    if (flags.zf) {
        p.push(pc(0x32e48fu), g[esi]);
        call_cell(p, pc(0x32e490u), pc(0x32e496u), Address::data(0x41b758u, 0x417cb8u), route);
    }
    call(pc(0x32e496u), pc(0x32a71fu), pc(0x32e49bu));
    p.ret(pc(0x32e49bu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void terminate(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(pc(0x32e4acu), 0u);
    p.push(pc(0x32e4aeu), 1u);
    p.call(pc(0x32e4b0u), pc(0x32e4b5u), pc(0x32e3e8u), [&](State &child) { exit_process<Literal, Image>(child, route); });
    p.gp[ecx] = p.pop(pc(0x32e4b5u));
    p.gp[ecx] = p.pop(pc(0x32e4b6u));
    p.ret(pc(0x32e4b7u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void fatal_error(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.call(pc(0x32ed75u), pc(0x32ed7au), pc(0x332361u), [&](State &child) { report_banner<Literal, Image>(child, route); });
    push_word(p, pc(0x32ed7au), p.gp[esp] + 4u);
    p.call(pc(0x32ed7eu), pc(0x32ed83u), pc(0x332335u), report_message<Literal, Image, State>);
    p.push(pc(0x32ed83u), 0xffu);
    const auto target = p.read(pc(0x32ed88u), Address::data(0x46e658u, 0x469598u), 4);
    state.push(pc(0x32ed88u), pc(0x32ed8eu));
    if (target == pc(0x32e4acu)) terminate<Literal, Image>(state, route);
    else route(state, target, pc(0x32ed88u));
    p.gp[ecx] = p.pop(pc(0x32ed8eu));
    p.gp[ecx] = p.pop(pc(0x32ed8fu));
    p.ret(pc(0x32ed90u), 0);
}
} // namespace halo2::native_tu15_crt_exit
