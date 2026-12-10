#pragma once

#include "gameplay/weapons/native_tu15_projectile_length_measure.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_direction_basis {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_tu15_leaves::ordered_mul_ss;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &x = state.xmm;

    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    }
    void save(unsigned pc, unsigned offset, std::uint32_t bits) {
        at(pc);
        w(state.memory, state.observe, pc, gp[0] + offset, 4, bits);
    }
    __m128 scalar(unsigned pc, std::uint32_t address) { return _mm_set_ss(f(load(pc, address))); }

    void normalize() {
        x[1] = scalar(0x122b92u, 0x46a0d0u);
        x[0] = scalar(0x122b9au, gp[4]);
        x[2] = scalar(0x122b9fu, gp[0]);
        at(0x122ba3u); x[1] = _mm_div_ss(x[1], x[0]);
        at(0x122ba7u); x[2] = ordered_mul_ss(x[2], x[1]);
        save(0x122babu, 0u, u(_mm_cvtss_f32(x[2])));
        at(0x122bafu); x[2] = x[1];
        x[2] = ordered_mul_ss(x[2], scalar(0x122bb2u, gp[0] + 4u));
        x[1] = ordered_mul_ss(x[1], scalar(0x122bb7u, gp[0] + 8u));
        save(0x122bbcu, 4u, u(_mm_cvtss_f32(x[2])));
        save(0x122bc1u, 8u, u(_mm_cvtss_f32(x[1])));
    }

    void copy_default() {
        gp[2] = load(0x122bc8u, gp[1]);
        at(0x122bcau); x[0] = _mm_setzero_ps();
        save(0x122bcdu, 0u, gp[2]);
        gp[2] = load(0x122bcfu, gp[1] + 4u);
        save(0x122bd2u, 4u, gp[2]);
        gp[1] = load(0x122bd5u, gp[1] + 8u);
        save(0x122bd8u, 8u, gp[1]);
    }

    void restore(unsigned pc) {
        at(pc); gp[1] = state.pop();
        at(pc + 1u); state.pop();
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void run() {
        at(0x122b60u);
        native_two_bone_solve::push_word(state, 0x122b60u, gp[1]);
        native_projectile_length_measure::measure(state, gp[0], gp[4], 0x122b61u, 0x122b84u);
        at(0x122b90u);
        if (!state.flags.cf && !state.flags.zf) {
            copy_default();
            restore(0x122bdbu);
        } else {
            normalize();
            restore(0x122bc6u);
        }
    }
};
} // namespace detail

inline void normalize_or_default(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).run(); }

} // namespace halo2::native_projectile_direction_basis
