#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_mappack11_crt_float {

template<class State>
void register_formatters(State& state) {
    const auto at = [&](std::uint32_t site) {
        if (state.services.instruction) state.services.instruction(site);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t slot, std::uint32_t formatter) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, slot, 4, formatter);
    };

    at(0x329050u);
    auto& result = state.gp[0];
    result = 0x32e2a0u;
    at(0x329055u);
    physics_step_detail::w(state.memory, state.observe, 0x329055u, 0x469bc0u, 4, result);
    store(0x32905au, 0x469bc4u, 0x32df4du);
    store(0x329064u, 0x469bc8u, 0x32dfb2u);
    store(0x32906eu, 0x469bccu, 0x32def5u);
    store(0x329078u, 0x469bd0u, 0x32df98u);
    at(0x329082u);
    physics_step_detail::w(state.memory, state.observe, 0x329082u, 0x469bd4u, 4, result);
    at(0x329087u);
    (void)state.pop();
}

template<class State>
void finish_constructor(State& state) {
    if (state.services.instruction) state.services.instruction(0x329099u);
    state.require_x87();
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fnclex" ::: "memory");
    state.fp.status &= 0x7f00u;
#else
    throw std::runtime_error("Required MapPack11 CRT x87 status backend unavailable");
#endif
    if (state.services.instruction) state.services.instruction(0x32909bu);
    (void)state.pop();
}

template<class State, class Initialize>
void construct_formatters(State& state, Initialize initialize) {
    const auto at = [&](std::uint32_t site) {
        if (state.services.instruction) state.services.instruction(site);
    };
    at(0x329088u);
    native_crt_stack::push(state, 0x329088u, 0x32908du);
    register_formatters(state);
    at(0x32908du);
    const auto argument = physics_step_detail::r(state.memory, state.gp[4] + 4u);
    state.flags.minus(argument, 0, 4);
    at(0x329092u);
    if (!state.flags.zf) {
        at(0x329094u);
        native_crt_stack::push(state, 0x329094u, 0x329099u);
        // The optional FP-control owner is entered with its original cdecl
        // stack and returns to the unconditional FNCLEX continuation.
        initialize(state, 0x32b1f3u, 0x329094u);
    }
    finish_constructor(state);
}

} // namespace halo2::native_mappack11_crt_float
