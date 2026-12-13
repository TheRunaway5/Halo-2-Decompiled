#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "rendering/renderer/native_tu15_virtual_alloc_wrapper_systems.hpp"

namespace halo2::native_virtual_alloc_wrapper_detail {

struct Tu15AllocationAddresses {
    constexpr std::uint32_t observation(std::uint32_t site) const { return site; }
    constexpr std::uint32_t store(std::uint32_t site) const { return site; }
    constexpr std::uint32_t continuation(std::uint32_t site) const { return site; }
    constexpr std::uint32_t import_cell() const { return native_virtual_alloc_wrapper::nt_alloc_vm_import_global; }
};

template<bool Literal, class State, class Dispatch, class SetLastStatus, class Addresses = Tu15AllocationAddresses>
void run_observed(State &state, Dispatch dispatch, SetLastStatus set_last_status, Addresses addresses = {}) {
    using namespace native_object_tick_detail::boundary;
    namespace logic = halo2::native_virtual_alloc_wrapper;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    const auto at = [&](std::uint32_t site) { port.at(addresses.observation(site)); };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        native_crt_stack::push(state, addresses.store(site), value);
    };

    at(0x33b3acu);
    push(0x33b3acu, g[ebp]);
    at(0x33b3adu);
    g[ebp] = g[esp];
    at(0x33b3afu);
    const auto protect = physics_step_detail::r(state.memory, g[ebp] + 0x14u, 4);
    push(0x33b3afu, protect);
    at(0x33b3b2u);
    g[eax] = g[ebp] + 0xcu;
    at(0x33b3b5u);
    const auto alloc_type = physics_step_detail::r(state.memory, g[ebp] + 0x10u, 4);
    push(0x33b3b5u, alloc_type);
    at(0x33b3b8u);
    push(0x33b3b8u, g[eax]);
    at(0x33b3b9u);
    push(0x33b3b9u, logic::zero_bits_arg);
    at(0x33b3bbu);
    g[eax] = g[ebp] + 8u;
    at(0x33b3beu);
    push(0x33b3beu, g[eax]);

    at(0x33b3bfu);
    const auto allocate = physics_step_detail::r(state.memory, addresses.import_cell(), 4);
    push(0x33b3bfu, addresses.continuation(0x33b3c5u));
    dispatch(state, allocate, addresses.store(0x33b3bfu));
    at(0x33b3c5u);
    port.flags.logic(g[eax], 4);
    at(0x33b3c7u);
    if (port.flags.sf == port.flags.of) {
        at(0x33b3c9u);
        g[eax] = physics_step_detail::r(state.memory, g[ebp] + 8u, 4);
        at(0x33b3ccu);
    } else {
        at(0x33b3ceu);
        push(0x33b3ceu, g[eax]);
        at(0x33b3cfu);
        push(0x33b3cfu, addresses.continuation(0x33b3d4u));
        set_last_status(state);
        at(0x33b3d4u);
        g[eax] = port.flags.logic(0, 4);
    }
    g[ebp] = port.pop(addresses.observation(0x33b3d6u));
    port.ret(addresses.observation(0x33b3d7u), logic::stack_cleanup_bytes);
}

} // namespace halo2::native_virtual_alloc_wrapper_detail
