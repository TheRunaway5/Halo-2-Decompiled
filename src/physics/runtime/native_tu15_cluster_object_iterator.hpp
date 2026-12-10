#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_cluster_object_iterator {

template<class State>
struct Iterator {
    State &state;
    decltype(state.gp) &g = state.gp;
    decltype(state.flags) &flags = state.flags;

    void begin() {
        g[0] = std::int16_t(read(0xba970u, g[4] + 4u, 2));
        g[1] = read(0xba975u, 0x4eabb0u);
        g[0] = read(0xba97bu, g[1] + g[0] * 4u);
        at(0xba97eu); flags.minus(g[0], no_datum, 4);
        write(0xba981u, g[3], g[0]);
        at(0xba983u);
        advance(0u, 8u);
    }

    void next() {
        g[0] = read(0xba9e0u, g[3]);
        at(0xba9e2u); flags.minus(g[0], no_datum, 4);
        at(0xba9e5u);
        advance(0x62u, 4u);
    }

private:
    static constexpr std::uint32_t no_datum = 0xffffffffu;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4, value);
    }

    void push(std::uint32_t pc, unsigned reg) { at(pc); state.push(pc, g[reg]); }
    void pop(std::uint32_t pc, unsigned reg) { at(pc); g[reg] = state.pop(); }

    // Begin and next share the row walk. The return pops the arguments of the
    // caller that selected the row, including when the list is exhausted.
    void advance(std::uint32_t site, unsigned argument_bytes) {
        if (flags.zf) {
            at(0xba9d2u + site); g[0] = flags.logic(no_datum, 4);
            at(0xba9d5u + site); state.pop(); g[4] += argument_bytes;
            return;
        }
        g[1] = read(0xba985u + site, 0x4eabb4u);
        g[2] = read(0xba98bu + site, g[1] + 0x44u);
        push(0xba98eu + site, 5);
        g[5] = read(0xba98fu + site, g[4] + 4u + argument_bytes);
        push(0xba993u + site, 6);
        at(0xba994u + site); g[0] = flags.logic(g[0] & 0xffffu, 4);
        g[0] = flags.product(g[0], read(0xba999u + site, g[1] + 0x24u));
        at(0xba99du + site); g[6] = g[1] + 0x24u;
        push(0xba9a0u + site, 7);
        at(0xba9a1u + site); g[7] = g[1] + 0x44u;
        at(0xba9a4u + site); g[0] = flags.plus(g[0], g[2], 4);
        g[2] = read(0xba9a6u + site, g[0] + 8u);
        at(0xba9a9u + site); flags.minus(g[2], no_datum, 4);
        at(0xba9acu + site); g[1] = g[0] + 0xcu;
        write(0xba9afu + site, g[5], g[1]);
        at(0xba9b2u + site);
        if (!flags.zf) {
            at(0xba9b4u + site); g[1] = g[2];
            at(0xba9b6u + site); g[1] = flags.logic(g[1] & 0xffffu, 4);
            g[1] = flags.product(g[1], read(0xba9bcu + site, g[6]));
            g[6] = read(0xba9bfu + site, g[7]);
            at(0xba9c1u + site);
            at(0xba9c5u + site); g[1] = flags.plus(g[1], g[6], 4);
        }
        pop(0xba9c7u + site, 7);
        pop(0xba9c8u + site, 6);
        write(0xba9c9u + site, g[3], g[2]);
        g[0] = read(0xba9cbu + site, g[0] + 4u);
        pop(0xba9ceu + site, 5);
        at(0xba9cfu + site); state.pop(); g[4] += argument_bytes;
    }
};

} // namespace halo2::native_tu15_cluster_object_iterator
