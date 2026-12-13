#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_lock_cleanup {

template<bool Literal, SourcePhysicsContactImage Image, class State, class Release>
void finish_initialization_lock(State &state, Release release) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> frame{state, nullptr, nullptr, {}};
    frame.at(pc(0x32b0aeu));
    native_crt_stack::push(state, pc(0x32b0aeu), pc(0x32b0b3u));
    release(state);
    frame.ret(pc(0x32b0b3u), 0);
}

template<bool Literal, bool Acquire, SourcePhysicsContactImage Image,
         class State, class Lock>
void initialization_lock(State &state, Lock lock) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto entry = Acquire ? 0x32e3d6u : 0x32e3dfu;
    Port<State, true, Literal> frame{state, nullptr, nullptr, {}};

    frame.at(pc(entry));
    native_crt_stack::push(state, pc(entry), 8u);
    frame.at(pc(entry + 2u));
    native_crt_stack::push(state, pc(entry + 2u), pc(entry + 7u));
    lock(state);
    frame.gp[ecx] = frame.pop(pc(entry + 7u));
    frame.ret(pc(entry + 8u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_dynamic_locks(State &state, Route route) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto begin = Address::data(0x46eb40u, 0x469a80u);
    constexpr auto end = Address::data(0x46ec60u, 0x469ba0u);
    Port<State, true, Literal> frame{state, nullptr, nullptr, {}};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    const auto at = [&](std::uint32_t site) { frame.at(pc(site)); };
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };

    at(0x330bb5u); native_crt_stack::push(state, pc(0x330bb5u), g[esi]);
    at(0x330bb6u); g[esi] = begin;
    do {
        at(0x330bbbu); g[eax] = read(g[esi]);
        at(0x330bbdu); flags.logic(g[eax], 4);
        at(0x330bbfu);
        if (!flags.zf) {
            at(0x330bc1u); flags.minus(read(g[esi] + 4), 1, 4);
            at(0x330bc5u);
            if (!flags.zf) {
                at(0x330bc7u); native_crt_stack::push(state, pc(0x330bc7u), g[eax]);
                at(0x330bc8u); native_crt_stack::push(state, pc(0x330bc8u), pc(0x330bcdu));
                route(state, pc(0x32ed91u), pc(0x330bc8u), false);
                at(0x330bcdu);
                const auto slot = g[esi];
                (void)read(slot);
                const auto zero = flags.logic(0, 4);
                physics_step_detail::w(state.memory, state.observe, pc(0x330bcdu), slot, 4, zero);
                g[ecx] = frame.pop(pc(0x330bd0u));
            }
        }
        at(0x330bd1u); g[esi] = flags.plus(g[esi], 8, 4);
        at(0x330bd4u); flags.minus(g[esi], end, 4);
        at(0x330bdau);
    } while (flags.sf != flags.of);
    g[esi] = frame.pop(pc(0x330bdcu));
    frame.ret(pc(0x330bddu), 0);
}

} // namespace halo2::native_tu15_crt_lock_cleanup
