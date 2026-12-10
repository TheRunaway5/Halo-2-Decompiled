#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_response_handoff {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned bytes = 4) {
        at(pc);
        return r(state.memory, address, bytes);
    }
    void save(unsigned pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, value);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    // The original secondary impact event is conditional on session mode,
    // collision kind and the collision record's flag bit 3.
    bool needs_secondary_event() {
        gp[2] = load(0x100192u, 0x4f3218u);
        flags.minus(load(0x100198u, gp[2] + 0xcu, 1), 4u, 1);
        at(0x10019cu);
        if (flags.zf) return false;
        gp[0] = load(0x1001a2u, gp[5]);
        at(0x1001a5u); flags.minus(gp[0], 1u, 4);
        at(0x1001a8u);
        if (!flags.zf) {
            at(0x1001aau); flags.minus(gp[0], 3u, 4);
            at(0x1001adu);
            if (!flags.zf) return false;
        }
        flags.logic(load(0x1001b3u, gp[5] + 0x58u, 1) & 8u, 1);
        at(0x1001b7u);
        return !flags.zf;
    }

    bool publish_hit_point() {
        gp[7] = load(0x1002c1u, gp[4] + 0x234u);
        at(0x1002c8u); gp[0] = gp[5] + 8u;
        gp[2] = load(0x1002cbu, gp[0]);
        at(0x1002cdu); gp[1] = gp[7];
        save(0x1002cfu, gp[1], gp[2]);
        gp[2] = load(0x1002d1u, gp[0] + 4u);
        save(0x1002d4u, gp[1] + 4u, gp[2]);
        gp[0] = load(0x1002d7u, gp[0] + 8u);
        save(0x1002dau, gp[1] + 8u, gp[0]);
        gp[0] = load(0x1002ddu, gp[4] + 0x10u);
        at(0x1002e1u); flags.minus(state.reg(0, 2, 0), 2u, 2);
        at(0x1002e5u);
        return flags.zf;
    }
};
} // namespace detail

inline bool needs_secondary_event(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).needs_secondary_event();
}
inline bool publish_hit_point(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).publish_hit_point();
}

} // namespace halo2::native_projectile_response_handoff
