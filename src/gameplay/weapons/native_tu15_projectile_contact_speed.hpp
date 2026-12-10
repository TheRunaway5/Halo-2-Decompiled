#pragma once

#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_contact_speed {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_add_ss;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &x = state.xmm;
    decltype(WorldState::flags) &flags = state.flags;

    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned bytes = 4) {
        at(pc);
        return r(state.memory, address, bytes);
    }
    __m128 scalar(unsigned pc, std::uint32_t address) { return _mm_set_ss(f(load(pc, address))); }

    void measure() {
        flags.minus(load(0x1005c9u, gp[4] + 0x10u, 2), 3u, 2);
        x[2] = scalar(0x1005cfu, gp[6] + 4u);
        x[1] = scalar(0x1005d4u, gp[6] + 8u);
        x[0] = scalar(0x1005d9u, gp[6]);
        x[4] = scalar(0x1005ddu, 0x46a0d0u);
        at(0x1005e5u); x[3] = _mm_setzero_ps();
        at(0x1005e8u); x[5] = x[2];
        at(0x1005ebu); x[5] = ordered_mul_ss(x[5], x[2]);
        at(0x1005efu); x[0] = ordered_mul_ss(x[0], x[0]);
        at(0x1005f3u); x[2] = x[1];
        at(0x1005f6u); x[0] = ordered_add_ss(x[0], x[5]);
        at(0x1005fau); x[2] = ordered_mul_ss(x[2], x[1]);
        at(0x1005feu); x[0] = ordered_add_ss(x[0], x[2]);
    }

    void update_low_speed_counter() {
        at(0x100602u);
        if (flags.zf) return;
        gp[0] = load(0x100604u, gp[4] + 0x24u);
        x[1] = scalar(0x100608u, gp[0] + 0xdcu);
        at(0x100610u); x[2] = x[1];
        at(0x100613u); x[2] = ordered_mul_ss(x[2], x[1]);
        at(0x100617u); flags.scalar_compare(x[2], x[0], false);
        at(0x10061au);
        if (flags.cf || flags.zf) return;
        gp[1] = load(0x10061cu, 0x4ecbd0u);
        gp[2] = load(0x100622u, gp[1] + 0x44u);
        gp[0] = load(0x100625u, gp[4] + 0x2cu);
        gp[0] = load(0x100629u, gp[2] + gp[0] + 8u);
        at(0x10062du); gp[1] = 1u;
        flags.minus(load(0x100632u, gp[0] + 0x130u, 2), 1u, 2);
        at(0x100639u);
        if (flags.sf != flags.of) {
            at(0x10063bu); w(state.memory, state.observe, 0x10063bu, gp[0] + 0x130u, 2, 1u);
        }
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    bool needs_stop_check() {
        measure();
        update_low_speed_counter();
        x[1] = scalar(0x100642u, 0x46a4c0u);
        at(0x10064au); flags.scalar_compare(x[1], x[0], false);
        at(0x10064du);
        if (flags.cf || flags.zf) return false;
        at(0x100653u);
        const auto address = gp[3] + 0x12cu;
        const auto updated = flags.logic(r(state.memory, address, 4) | 0x10u, 4);
        w(state.memory, state.observe, 0x100653u, address, 4, updated);
        x[0] = scalar(0x10065au, gp[5] + 0x30u);
        flags.scalar_compare(x[0], scalar(0x10065fu, 0x456918u), false);
        at(0x100666u);
        return !flags.cf && !flags.zf;
    }
};
} // namespace detail

inline bool needs_stop_check(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).needs_stop_check();
}

} // namespace halo2::native_projectile_contact_speed
