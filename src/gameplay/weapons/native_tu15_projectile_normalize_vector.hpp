#pragma once

#include "gameplay/weapons/native_tu15_projectile_length_measure.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_normalize_vector_bridge.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_tu15_projectile_normalize_vector {

// The caller has already published its return word. The exact path retains
// the original scratch and vector stores when the fast service declines.
template<bool LiteralCallbacks = true, class State>
void normalize(State &state) {
    if (native_tu15_normalize_vector_try(state, NativeTu15NormalizeProfile::Tu15Literal)) return;

    auto &gp = state.gp;
    auto &xmm = state.xmm;
    const auto vector = gp[0];
    const auto at = [&](std::uint32_t pc) {
        if constexpr (LiteralCallbacks) state.instruction_literal(pc);
        else if (state.services.instruction) state.services.instruction(pc);
    };
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state.memory, address, 4)));
    };
    const auto publish = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4,
                               physics_step_detail::u(_mm_cvtss_f32(value)));
    };
    using native_tu15_leaves::ordered_mul_ss;

    at(0x30bd0u);
    native_two_bone_solve::push_word(state, 0x30bd0u, gp[1]);
    native_projectile_length_measure::measure<LiteralCallbacks>(state, vector, gp[4], 0x30bd1u, 0x30bf4u);
    at(0x30c00u);
    if (!state.flags.cf && !state.flags.zf) {
        at(0x30c38u); xmm[0] = _mm_setzero_ps();
        at(0x30c3bu); gp[1] = state.pop();
        at(0x30c3cu); state.pop();
        return;
    }

    xmm[1] = scalar(0x30c02u, 0x46a0d0u);
    xmm[0] = scalar(0x30c0au, gp[4]);
    xmm[2] = scalar(0x30c0fu, vector);
    at(0x30c13u); xmm[1] = _mm_div_ss(xmm[1], xmm[0]);
    at(0x30c17u); xmm[2] = ordered_mul_ss(xmm[2], xmm[1]);
    publish(0x30c1bu, vector, xmm[2]);
    at(0x30c1fu); xmm[2] = xmm[1];
    xmm[2] = ordered_mul_ss(xmm[2], scalar(0x30c22u, vector + 4u));
    xmm[1] = ordered_mul_ss(xmm[1], scalar(0x30c27u, vector + 8u));
    publish(0x30c2cu, vector + 4u, xmm[2]);
    publish(0x30c31u, vector + 8u, xmm[1]);
    at(0x30c36u); gp[1] = state.pop();
    at(0x30c37u); state.pop();
}

} // namespace halo2::native_tu15_projectile_normalize_vector
