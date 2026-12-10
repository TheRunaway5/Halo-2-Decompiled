#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_effect_iteration {

enum class NextEffect { scan, secondary, complete };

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
    std::uint32_t local(unsigned offset) const { return gp[4] + offset; }
    void test_local_byte(unsigned read, unsigned test, unsigned offset) {
        state.set(0, load(read, local(offset), 1), 1, 0);
        at(test); flags.logic(state.reg(0, 1, 0), 1);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    bool suppress_for_session() {
        test_local_byte(0x1008e2u, 0x1008e6u, 0x33u);
        at(0x1008e8u);
        if (!flags.zf) return false;
        test_local_byte(0x1008eau, 0x1008eeu, 0x1bu);
        at(0x1008f0u);
        if (!flags.zf) return true;
        test_local_byte(0x1008f6u, 0x1008fau, 0x1au);
        at(0x1008fcu);
        return !flags.zf;
    }

    bool begin_effects() {
        state.xmm[0] = _mm_set_ss(f(load(0x100902u, local(0x58u))));
        flags.scalar_compare(state.xmm[0], _mm_set_ss(f(load(0x100908u, 0x46a130u))), false);
        at(0x10090fu);
        if (flags.cf || flags.zf) return false;
        gp[6] = load(0x100915u, local(0x2cu));
        at(0x100919u); state.set(0, flags.logic(0u, 1), 1, 0);
        at(0x10091bu); gp[7] = flags.logic(0u, 4);
        at(0x10091du); gp[3] = 1u;
        return true;
    }

    bool has_effect() {
        gp[1] = load(0x100922u, local(0xf4u) + gp[7] * 4u);
        at(0x100929u); flags.minus(gp[1], 0xffffffffu, 4);
        at(0x10092cu);
        return !flags.zf;
    }

    NextEffect advance_effect() {
        at(0x100996u); gp[7] = flags.increment(gp[7], 4, false);
        at(0x100997u); flags.minus(gp[7], 3u, 4);
        at(0x10099au);
        if (flags.cf) return NextEffect::scan;
        gp[1] = load(0x10099cu, local(0x24u));
        gp[1] = load(0x1009a0u, gp[1] + 0x144u);
        at(0x1009a6u); flags.minus(gp[1], 0xffffffffu, 4);
        at(0x1009a9u);
        return flags.zf ? NextEffect::complete : NextEffect::secondary;
    }
};
} // namespace detail

inline bool suppress_for_session(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).suppress_for_session();
}
inline bool begin_effects(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).begin_effects();
}
inline bool has_effect(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).has_effect();
}
inline NextEffect advance_effect(physics_world_runtime_detail::WorldState &state) {
    return detail::Frame(state).advance_effect();
}

} // namespace halo2::native_projectile_effect_iteration
