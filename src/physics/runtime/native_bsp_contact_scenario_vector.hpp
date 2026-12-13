#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_bsp_contact_scenario_vector {

// The default vector is published first so it remains visible when the
// scenario query is unavailable or returns no match.
template<bool Literal, class State, class Query, class Apply>
void load(State &state, Query query, Apply apply) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &source = g[eax];
    auto &target = g[ecx];
    auto &word = g[edx];
    auto &result = g[esi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address) {
        return port.read(pc, address, 4u);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };

    at(0xd6d10u); stack = flags.minus(stack, 0x38u, 4u);
    push(0xd6d13u, result);
    at(0xd6d14u); result = source;
    source = read(0xd6d16u, 0x474c34u);
    at(0xd6d1bu); source = flags.plus(source, 4u, 4u);
    word = read(0xd6d1eu, source);
    at(0xd6d20u); target = result;
    port.store(0xd6d22u, target, 4u, word);
    word = read(0xd6d24u, source + 4u);
    port.store(0xd6d27u, target + 4u, 4u, word);
    source = read(0xd6d2au, source + 8u);
    port.store(0xd6d2du, target + 8u, 4u, source);
    source = read(0xd6d30u, 0x4ecc14u);
    at(0xd6d35u); flags.logic(source, 4u);
    at(0xd6d37u);
    if (!flags.zf) {
        word = read(0xd6d39u, stack + 0x40u);
        at(0xd6d3du); target = stack + 4u;
        push(0xd6d41u, target);
        push(0xd6d42u, word);
        push(0xd6d43u, 0xd6d48u);
        query(state);
        at(0xd6d48u); flags.logic(source & 0xffu, 1u);
        at(0xd6d4au);
        if (!flags.zf) {
            at(0xd6d4cu); source = stack + 0x40u;
            push(0xd6d50u, source);
            push(0xd6d51u, result);
            at(0xd6d52u); result = stack + 0xcu;
            push(0xd6d56u, 0xd6d5bu);
            apply(state);
        }
    }
    at(0xd6d5bu); state.set(eax, flags.logic(0u, 1u), 1u);
    result = port.pop(0xd6d5du);
    at(0xd6d5eu); stack = flags.plus(stack, 0x38u, 4u);
    port.ret(0xd6d61u, 4u);
}

} // namespace halo2::native_bsp_contact_scenario_vector
