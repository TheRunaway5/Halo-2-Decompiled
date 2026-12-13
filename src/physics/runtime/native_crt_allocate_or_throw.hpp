#pragma once

#include "halo2/detail/native_crt_allocation.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_crt_allocation {

template<std::uint32_t Offset, class State, class Resolve, class Allocate, class Route>
void allocate_or_throw(State& state, Resolve resolve, Allocate allocate, Route route) {
    Frame<State, Offset> frame{state};
    auto& flags = frame.flags();
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        frame.at(site);
        native_crt_stack::push(state, frame.observation_site(site), value);
    };
    const auto push_size = [&](std::uint32_t site) {
        frame.at(site);
        native_crt_stack::push(state, frame.observation_site(site), frame.record);
    };

    push_size(0x32684bu);
    frame.at(0x32684cu);
    frame.record = physics_step_detail::r(state.memory, frame.stack + 8u);
    frame.at(0x326850u);
    for (;;) {
        push_size(0x326862u);
        push(0x326863u, resolve(0x326868u));
        allocate(state);
        frame.at(0x326868u); flags.logic(frame.result, 4);
        frame.scratch = frame.pop(0x32686au);
        frame.at(0x32686bu);
        if (!flags.zf) break;

        push_size(0x326852u);
        push(0x326853u, resolve(0x326858u));
        route(state, resolve(0x3293b8u), 0x326853u);
        frame.at(0x326858u); flags.logic(frame.result, 4);
        frame.scratch = frame.pop(0x32685au);
        frame.at(0x32685bu);
        if (flags.zf) {
            // The original terminal branch owns bad_alloc construction and
            // exception delivery. Its call frame is still live here.
            push(0x32685du, resolve(0x326862u));
            route(state, resolve(0x3268aeu), 0x32685du);
        }
    }
    frame.record = frame.pop(0x32686du);
    (void)frame.pop(0x32686eu);
}

} // namespace halo2::native_crt_allocation
