#pragma once

#include "physics/runtime/native_tu15_partition_temporary_abi.hpp"

namespace halo2::native_main_heap_statistics_detail {
inline constexpr std::uint32_t fixed_heap_statistics = 0x232d90u;
inline constexpr std::uint32_t default_heap_statistics = 0x2335f0u;
inline constexpr std::uint32_t secondary_heap_statistics = 0x233650u;

template<class State>
bool run(State &state, std::uint32_t entry) {
    if (!native_partition_temporary_detail::admitted(state)) return false;

    const bool fixed = entry == fixed_heap_statistics;
    const bool emergency = entry == default_heap_statistics;
    auto &g = state.gp;
    const auto pc = [&](std::uint32_t site) { state.instruction_literal(site); };
    const auto read = [&](std::uint32_t site, std::uint32_t address) {
        pc(site);
        return physics_step_detail::r(state.memory, address, 4);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t field, std::uint32_t value) {
        pc(site);
        physics_step_detail::w(state.memory, state.observe, site, g[1] + field, 4, value);
    };
    const auto finish = [&](std::uint32_t site) {
        pc(site);
        state.pop();
    };

    if (!fixed) {
        pc(entry);
        state.flags.logic(g[0], 4);
        pc(entry + 2u);
        if (!g[0]) {
            const auto zero = emergency ? 0x23363au : 0x2336a0u;
            pc(zero);
            g[emergency ? 0 : 2] = state.flags.logic(0, 4);
            store(zero + 2u, 0, 0);
            store(zero + 4u, 4, 0);
            store(zero + 7u, 8, 0);
            store(zero + 10u, 12, 0);
            if (emergency) store(0x233647u, 16, 0);
            finish(emergency ? 0x23364au : 0x2336adu);
            return true;
        }
    }

    const auto count_field = emergency ? 12u : 8u;
    store(fixed ? entry : entry + 4u, 0, fixed ? 0x15040u : 0x30u);
    const auto core = fixed ? 0x232d96u : entry + 0xau;
    // The allocation count and metadata are reloaded at their original
    // sites so changes after an output store are visible to the next read.
    g[2] = read(core, g[0] + 0x20u);
    store(core + 3u, count_field, g[2]);
    pc(core + 6u);
    state.push(core + 6u, g[6]);
    store(core + 7u, 4, 0);
    g[6] = read(core + 14u, g[0] + 0x20u);
    pc(core + 17u);
    g[2] = state.flags.logic(0, 4);
    pc(core + 19u);
    state.flags.logic(g[6], 4);
    pc(core + 21u);
    if (std::bit_cast<std::int32_t>(g[6]) > 0) {
        pc(core + 23u);
        state.push(core + 23u, g[3]);
        pc(core + 24u);
        g[6] = state.flags.logic(0, 4);
        pc(core + 26u);
        state.push(core + 26u, g[5]);
        do {
            g[3] = read(core + 27u, g[0] + (fixed ? 0x18u : 0x1cu));
            g[5] = read(core + 30u, g[0] + (fixed ? 0x1cu : 0x18u));
            pc(core + 33u);
            g[3] = state.flags.minus(g[3], g[6], 4);
            g[3] = read(core + 35u, g[3] + g[5] - 4u);
            pc(core + 39u);
            const auto used_bytes = state.flags.plus(
                physics_step_detail::r(state.memory, g[1] + 4u, 4), g[3], 4);
            physics_step_detail::w(state.memory, state.observe, core + 39u, g[1] + 4u, 4, used_bytes);
            g[3] = read(core + 42u, g[0] + 0x20u);
            pc(core + 45u);
            g[2] = state.flags.increment(g[2], 4, false);
            pc(core + 46u);
            g[6] = state.flags.plus(g[6], 8, 4);
            pc(core + 49u);
            state.flags.minus(g[2], g[3], 4);
            pc(core + 51u);
        } while (std::bit_cast<std::int32_t>(g[2]) < std::bit_cast<std::int32_t>(g[3]));
        pc(core + 53u);
        g[5] = state.pop();
        pc(core + 54u);
        g[3] = state.pop();
    }

    if (!fixed && !emergency) {
        g[0] = read(0x233691u, g[0] + 0x20u);
        store(0x233694u, count_field, g[0]);
        store(0x233697u, 12, 0);
        pc(0x23369eu);
        g[6] = state.pop();
        finish(0x23369fu);
    } else {
        store(core + 55u, emergency ? 16u : 12u, 0);
        pc(core + 62u);
        g[6] = state.pop();
        finish(core + 63u);
    }
    return true;
}
} // namespace halo2::native_main_heap_statistics_detail
