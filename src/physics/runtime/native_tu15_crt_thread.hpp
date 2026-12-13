#pragma once

#include "halo2/detail/native_crt_allocation.hpp"
#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_crt_exit.hpp"

namespace halo2::native_tu15_crt_thread {
using namespace native_object_tick_detail::boundary;

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Context>
void errno_address(State &state, Context context) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.call(pc(0x32f1e5u), pc(0x32f1eau), pc(0x330179u), context);
    p.at(pc(0x32f1eau)); p.gp[eax] = p.flags.plus(p.gp[eax], 8u, 4);
    p.ret(pc(0x32f1edu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void thread_token(State &state) {
    constexpr auto pc = native_crt_image::Addresses<Image>::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &result = p.gp[eax];
    result = p.read(pc(0x2dc124u), state.fs_base + 0x28u, 4);
    result = p.read(pc(0x2dc12au), result + 0x12cu, 4);
    p.ret(pc(0x2dc130u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void update_thread_notifications(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    constexpr auto lock = Address::data(0x46de60u, 0x468da0u);
    constexpr auto head = Address::data(0x46de7cu, 0x468dbcu);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x2dbf99u), g[esi]);
    p.at(pc(0x2dbf9au)); g[esi] = lock;
    p.push(pc(0x2dbf9fu), g[esi]);
    native_tu15_crt_exit::call_cell(p, pc(0x2dbfa0u), pc(0x2dbfa6u), Address::data(0x41b680u, 0x417be0u), route);
    p.flags.minus(p.read(pc(0x2dbfa6u), g[esp] + 0xcu, 4), 0u, 4);
    p.at(pc(0x2dbfabu));
    if (!p.flags.zf) {
        g[ecx] = p.read(pc(0x2dbfadu), head + 4u, 4);
        g[eax] = p.read(pc(0x2dbfb3u), g[esp] + 8u, 4);
        p.store(pc(0x2dbfb7u), g[eax], 4, head);
        p.store(pc(0x2dbfbdu), g[eax] + 4u, 4, g[ecx]);
        p.store(pc(0x2dbfc0u), g[ecx], 4, g[eax]);
        p.store(pc(0x2dbfc2u), head + 4u, 4, g[eax]);
        p.at(pc(0x2dbfc7u));
    } else {
        g[ecx] = p.read(pc(0x2dbfc9u), g[esp] + 8u, 4);
        g[eax] = p.read(pc(0x2dbfcdu), g[ecx], 4);
        g[ecx] = p.read(pc(0x2dbfcfu), g[ecx] + 4u, 4);
        p.store(pc(0x2dbfd2u), g[ecx], 4, g[eax]);
        p.store(pc(0x2dbfd4u), g[eax] + 4u, 4, g[ecx]);
    }
    p.push(pc(0x2dbfd7u), g[esi]);
    native_tu15_crt_exit::call_cell(p, pc(0x2dbfd8u), pc(0x2dbfdeu), Address::data(0x41b67cu, 0x417bdcu), route);
    g[esi] = p.pop(pc(0x2dbfdeu));
    p.ret(pc(0x2dbfdfu), 8u);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void initialize_main_thread(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto module = Address::data(0x48d54cu, 0x48824cu);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.call_routed(route, pc(0x330316u), pc(0x33031bu), pc(0x330b6cu));
    p.at(pc(0x33031bu)); p.flags.logic(g[eax], 4);
    p.at(pc(0x33031du));
    if (p.flags.zf) {
        p.call_routed(route, pc(0x33031fu), pc(0x330324u), pc(0x330bb5u));
        p.at(pc(0x330324u));
    } else {
        p.push(pc(0x330326u), g[esi]);
        p.push(pc(0x330327u), 0x88u);
        p.push(pc(0x33032cu), 1u);
        p.call_routed(route, pc(0x33032eu), pc(0x330333u), pc(0x332383u));
        p.at(pc(0x330333u)); g[esi] = g[eax];
        p.at(pc(0x330335u)); p.flags.logic(g[esi], 4);
        g[eax] = p.read(pc(0x330337u), Address::data(0x48c920u, 0x487620u), 4);
        g[ecx] = p.pop(pc(0x33033cu));
        g[ecx] = p.pop(pc(0x33033du));
        g[ecx] = p.read(pc(0x33033eu), state.fs_base + 4u, 4);
        g[eax] = p.read(pc(0x330345u), g[ecx] + g[eax] * 4u, 4);
        p.store(pc(0x330348u), g[eax] + 0xcu, 4, g[esi]);
        p.at(pc(0x33034eu));
        if (p.flags.zf) {
            p.store(pc(0x330350u), 0x54u, 4, Address::data(0x46ecd8u, 0x469c18u));
            p.store(pc(0x33035au), 0x14u, 4, 1u);
        }
        p.call_routed(route, pc(0x330364u), pc(0x330369u), Address::xapi(0x2dc124u));
        (void)p.read(pc(0x330369u), g[esi] + 4u, 4);
        physics_step_detail::w(state.memory, state.observe, pc(0x330369u), g[esi] + 4u, 4,
                               p.flags.logic(0xffffffffu, 4));
        p.push(pc(0x33036du), 1u);
        p.store(pc(0x33036fu), g[esi], 4, g[eax]);
        p.push(pc(0x330371u), module);
        p.store(pc(0x330376u), module + 8u, 4, pc(0x332a5cu));
        p.call_routed(route, pc(0x330380u), pc(0x330385u), Address::xapi(0x2dbf99u));
        g[esi] = p.pop(pc(0x330385u));
    }
    p.at(pc(0x330386u)); g[eax] = p.flags.logic(0, 4);
    p.ret(pc(0x330388u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Allocate, class ThreadToken, class Route>
void thread_context(State &state, Allocate allocate, ThreadToken token, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    g[eax] = p.read(pc(0x330179u), state.fs_base + 0x24u, 1);
    p.at(pc(0x330181u)); flags.minus(g[eax] & 0xffu, 2u, 1);
    p.at(pc(0x330183u));
    if (!flags.cf) {
        p.push(pc(0x330185u), 10u);
        const auto target = p.read(pc(0x330187u), Address::data(0x41b758u, 0x417cb8u), 4);
        state.push(pc(0x330187u), pc(0x33018du));
        route(state, target, pc(0x330187u));
    }

    p.push(pc(0x33018du), g[esi]);
    p.push(pc(0x33018eu), g[edi]);
    g[eax] = p.read(pc(0x33018fu), state.fs_base + 0x28u, 4);
    flags.minus(p.read(pc(0x330195u), g[eax] + 0x28u, 4), 0u, 4);
    p.at(pc(0x330199u));
    if (flags.zf) {
        p.at(pc(0x3301b2u)); g[edi] = Address::data(0x573840u, 0x56b920u);
    } else {
        g[eax] = p.read(pc(0x33019bu), Address::data(0x48c920u, 0x487620u), 4);
        g[ecx] = p.read(pc(0x3301a0u), state.fs_base + 4u, 4);
        g[edi] = p.read(pc(0x3301a7u), g[ecx] + g[eax] * 4u, 4);
        p.at(pc(0x3301aau)); g[edi] = flags.plus(g[edi], 0xcu, 4);
        p.at(pc(0x3301b0u));
    }
    g[esi] = p.read(pc(0x3301b7u), g[edi], 4);
    p.at(pc(0x3301b9u)); flags.logic(g[esi], 4);
    p.at(pc(0x3301bbu));
    if (flags.zf) {
        p.push(pc(0x3301bdu), 0x88u);
        p.push(pc(0x3301c2u), 1u);
        p.call(pc(0x3301c4u), pc(0x3301c9u), pc(0x332383u), allocate);
        p.at(pc(0x3301c9u)); g[esi] = g[eax];
        p.at(pc(0x3301cbu)); flags.logic(g[esi], 4);
        g[ecx] = p.pop(pc(0x3301cdu));
        g[ecx] = p.pop(pc(0x3301ceu));
        p.at(pc(0x3301cfu));
        if (flags.zf) {
            p.push(pc(0x3301eeu), 0x10u);
            p.call_routed(route, pc(0x3301f0u), pc(0x3301f5u), pc(0x32ed75u));
            g[ecx] = p.pop(pc(0x3301f5u));
        } else {
            p.store(pc(0x3301d1u), g[edi], 4, g[esi]);
            p.store(pc(0x3301d3u), g[esi] + 0x54u, 4, Address::data(0x46ecd8u, 0x469c18u));
            p.store(pc(0x3301dau), g[esi] + 0x14u, 4, 1u);
            p.call(pc(0x3301e1u), pc(0x3301e6u), Address::xapi(0x2dc124u), token);
            (void)p.read(pc(0x3301e6u), g[esi] + 4u, 4);
            physics_step_detail::w(state.memory, state.observe, pc(0x3301e6u), g[esi] + 4u, 4,
                                   flags.logic(0xffffffffu, 4));
            p.store(pc(0x3301eau), g[esi], 4, g[eax]);
            p.at(pc(0x3301ecu));
        }
    }
    g[edi] = p.pop(pc(0x3301f6u));
    p.at(pc(0x3301f7u)); g[eax] = g[esi];
    g[esi] = p.pop(pc(0x3301f9u));
    p.ret(pc(0x3301fau), 0);
}

// The retry hook is a caller-owned function pointer loaded by the CRT.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void allocation_retry(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto offset = Address::legacy ? 0u : native_crt_allocation::crt_observation_offset;
    native_crt_allocation::retry<offset, Literal>(state, Address::data(0x48d4fcu, 0x4881fcu), Address::crt(0x32cf37u),
        [&](auto &child, auto target, auto site) { route(child, target, site + offset); });
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void allocate_zeroed(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x332383u), g[esi]);
    g[esi] = p.read(pc(0x332384u), g[esp] + 8u, 4);
    g[esi] = flags.product(g[esi], p.read(pc(0x332388u), g[esp] + 0xcu, 4));
    p.at(pc(0x33238du)); flags.logic(g[esi], 4);
    p.at(pc(0x33238fu));
    if (flags.zf) {
        p.at(pc(0x332391u)); g[esi] = flags.increment(g[esi], 4, false);
    }
    for (;;) {
        p.at(pc(0x332392u)); g[eax] = flags.logic(0, 4);
        p.at(pc(0x332394u)); flags.minus(g[esi], 0xffffffe0u, 4);
        p.at(pc(0x332397u));
        if (flags.cf || flags.zf) {
            flags.minus(p.read(pc(0x332399u), Address::data(0x573720u, 0x56b800u), 4), 3u, 4);
            p.at(pc(0x3323a0u));
            if (flags.zf) {
                p.at(pc(0x3323a2u)); g[esi] = flags.plus(g[esi], 0xfu, 4);
                p.at(pc(0x3323a5u)); g[esi] = flags.logic(g[esi] & ~0xfu, 4);
            }
            p.push(pc(0x3323a8u), g[esi]);
            p.push(pc(0x3323a9u), 8u);
            p.call_routed(route, pc(0x3323abu), pc(0x3323b0u), Address::xapi(0x2db419u));
            p.push(pc(0x3323b0u), g[eax]);
            p.call_routed(route, pc(0x3323b1u), pc(0x3323b6u), Address::xapi(0x2de70eu));
            p.at(pc(0x3323b6u)); flags.logic(g[eax], 4);
            p.at(pc(0x3323b8u));
            if (!flags.zf) break;
        }
        flags.minus(p.read(pc(0x3323bau), Address::data(0x48d6f8u, 0x4883f8u), 4), 0u, 4);
        p.at(pc(0x3323c1u));
        if (flags.zf) break;
        p.push(pc(0x3323c3u), g[esi]);
        p.call(pc(0x3323c4u), pc(0x3323c9u), pc(0x32cf28u),
               [&](State &child) { allocation_retry<Literal, Image>(child, route); });
        p.at(pc(0x3323c9u)); flags.logic(g[eax], 4);
        g[ecx] = p.pop(pc(0x3323cbu));
        p.at(pc(0x3323ccu));
        if (flags.zf) break;
    }
    g[esi] = p.pop(pc(0x3323ceu));
    p.ret(pc(0x3323cfu), 0);
}
} // namespace halo2::native_tu15_crt_thread
