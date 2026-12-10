#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_weapon_fire_animation {

template<class State> struct Animation {
    State &state;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        state.push(pc, value);
    }

    template<class FindGraph, class Play>
    void play(FindGraph find_graph, Play issue_animation) {
        auto &g = state.gp;
        at(0x1e1360u); g[1] = g[6];
        push(0x1e1362u, 0x1e1367u);
        find_graph(state);
        g[1] = read(0x1e1367u, g[4] + 0x20u);
        g[2] = read(0x1e136bu, g[4] + 0x1cu);
        push(0x1e136fu, g[1]);
        g[1] = read(0x1e1370u, g[4] + 0x1cu);
        push(0x1e1374u, g[2]);
        g[2] = read(0x1e1375u, g[4] + 0x1cu);
        push(0x1e1379u, g[1]);
        g[1] = read(0x1e137au, g[4] + 0x18u);
        push(0x1e137eu, g[2]);
        g[2] = read(0x1e137fu, g[4] + 0x14u);
        push(0x1e1383u, g[1]);
        push(0x1e1384u, g[2]);
        at(0x1e1385u); g[1] = g[6];
        push(0x1e1387u, 0x1e138cu);
        issue_animation(state);
        at(0x1e138cu); state.pop(); g[4] += 32u;
    }

    void replace_earliest(std::uint32_t read_pc, std::uint32_t index_pc,
                          std::uint32_t slot, unsigned index) {
        auto &g = state.gp;
        auto &flags = state.flags;
        g[6] = read(read_pc, g[0] + slot);
        at(read_pc + 3u); flags.minus(g[6], g[1], 4u);
        at(read_pc + 5u);
        if (flags.sf != flags.of) {
            at(index_pc); g[2] = index;
            at(index_pc + 5u); g[1] = g[6];
        }
    }

    void publish(std::uint32_t pc, unsigned width, std::uint32_t offset) {
        auto &g = state.gp;
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, g[0] + g[2] * 8u + offset,
                               width, state.reg(1, width, 0));
    }

    void record() {
        auto &g = state.gp;
        auto &flags = state.flags;
        g[1] = read(0x1eec30u, g[0]);
        push(0x1eec32u, g[6]);
        g[6] = read(0x1eec33u, g[0] + 8u);
        at(0x1eec36u); g[2] = flags.logic(0u, 4u);
        at(0x1eec38u); flags.minus(g[6], g[1], 4u);
        at(0x1eec3au);
        if (flags.sf != flags.of) {
            at(0x1eec3cu); g[2] = 1u;
            at(0x1eec41u); g[1] = g[6];
        }
        replace_earliest(0x1eec43u, 0x1eec4au, 16u, 2u);
        const auto fourth = read(0x1eec51u, g[0] + 24u);
        flags.minus(fourth, g[1], 4u);
        at(0x1eec54u); g[6] = state.pop();
        at(0x1eec55u);
        if (flags.sf != flags.of) { at(0x1eec57u); g[2] = 3u; }

        g[1] = read(0x1eec5cu, 0x51df54u);
        g[1] = read(0x1eec62u, g[1] + 8u);
        publish(0x1eec65u, 4u, 0u);
        state.set(1, read(0x1eec68u, g[4] + 4u, 2u), 2u, 0);
        publish(0x1eec6du, 2u, 4u);
        state.set(1, read(0x1eec72u, g[4] + 8u, 1u), 2u, 0);
        publish(0x1eec78u, 2u, 6u);
        at(0x1eec7du); state.pop(); g[4] += 8u;
    }
};

} // namespace halo2::native_tu15_weapon_fire_animation
