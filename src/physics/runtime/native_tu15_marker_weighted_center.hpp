#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"

namespace halo2::native_tu15_marker_weighted_center {

template<class State>
class WeightedCenter {
public:
    explicit WeightedCenter(State &state) : state_(state) {}

    // The body query has returned XMM0. Its integer mass is accumulated
    // before the original caller advances to the next body.
    bool accumulate_body() {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        using physics_step_detail::si;
        auto &gp = state_.gp;
        auto &xmm = state_.xmm;
        const auto stack = gp[esp];

        gp[edx] = read(0xe37e9u, stack + 0x18u);
        gp[eax] = read(0xe37edu, gp[edx]);
        gp[eax] = read(0xe37efu, gp[eax] + 0x3cu);
        xmm[1] = scalar(0xe37f2u, gp[eax] + 0x74u);
        xmm[2] = scalar(0xe37f7u, gp[eax] + 0x78u);
        at(0xe37fcu);
        gp[eax] = state_.flags.plus(gp[eax], 0x70u, 4);
        at(0xe37ffu);
        gp[ecx] = std::uint32_t(_mm_cvttss_si32(xmm[0]));
        xmm[0] = scalar(0xe3803u, gp[eax]);
        at(0xe3807u);
        xmm[3] = _mm_cvtsi32_ss(xmm[3], si(gp[ecx]));
        at(0xe380bu);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[3]);
        at(0xe380fu);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[3]);
        at(0xe3813u);
        xmm[2] = ordered_mul_ss(xmm[2], xmm[3]);
        xmm[3] = ordered_add_ss(xmm[3], scalar(0xe3817u, stack + 0x14u));
        at(0xe381du);
        gp[esi] = state_.flags.increment(gp[esi], 4, false);
        at(0xe381eu);
        gp[edx] = state_.flags.plus(gp[edx], 0x60u, 4);
        at(0xe3821u);
        state_.flags.minus(gp[esi], gp[ebp], 4);

        at(0xe3823u);
        xmm[0] = ordered_add_ss(xmm[0], xmm[6]);
        at(0xe3827u);
        xmm[1] = ordered_add_ss(xmm[1], xmm[5]);
        at(0xe382bu);
        xmm[2] = ordered_add_ss(xmm[2], xmm[4]);
        at(0xe382fu);
        xmm[6] = xmm[0];
        at(0xe3832u);
        xmm[5] = xmm[1];
        at(0xe3835u);
        xmm[4] = xmm[2];
        write_scalar(0xe3838u, stack + 0x14u, xmm[3]);
        write(0xe383eu, stack + 0x18u, gp[edx]);
        at(0xe3842u);
        if (state_.flags.sf != state_.flags.of) return true;

        xmm[7] = scalar(0xe3844u, stack + 0x4cu);
        xmm[2] = scalar(0xe384au, stack + 0x48u);
        xmm[1] = scalar(0xe3850u, stack + 0x44u);
        return false;
    }

    template<class Normalize>
    void normalize_displacement(Normalize normalize) {
        using native_tu15_leaves::ordered_mul_ss;
        auto &gp = state_.gp;
        auto &xmm = state_.xmm;
        const auto stack = gp[esp];

        xmm[0] = scalar(0xe3856u, 0x46a0d0u);
        at(0xe385eu);
        xmm[0] = _mm_div_ss(xmm[0], xmm[3]);
        at(0xe3862u);
        xmm[6] = ordered_mul_ss(xmm[6], xmm[0]);
        at(0xe3866u);
        xmm[5] = ordered_mul_ss(xmm[5], xmm[0]);
        at(0xe386au);
        xmm[4] = ordered_mul_ss(xmm[4], xmm[0]);
        at(0xe386eu);
        xmm[1] = _mm_sub_ss(xmm[1], xmm[6]);
        at(0xe3872u);
        xmm[2] = _mm_sub_ss(xmm[2], xmm[5]);
        at(0xe3876u);
        xmm[7] = _mm_sub_ss(xmm[7], xmm[4]);
        at(0xe387au);
        gp[eax] = stack + 0x44u;
        write_scalar(0xe387eu, stack + 0x2cu, xmm[6]);
        write_scalar(0xe3884u, stack + 0x30u, xmm[5]);
        write_scalar(0xe388au, stack + 0x34u, xmm[4]);
        write_scalar(0xe3890u, stack + 0x44u, xmm[1]);
        write_scalar(0xe3896u, stack + 0x48u, xmm[2]);
        write_scalar(0xe389cu, stack + 0x4cu, xmm[7]);
        at(0xe38a2u);
        state_.push(0xe38a2u, 0xe38a7u);
        normalize(state_);
    }

private:
    enum Register { eax, ecx, edx, esp = 4, ebp, esi };
    State &state_;

    void at(std::uint32_t pc) { state_.instruction_literal(pc); }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return physics_step_detail::r(state_.memory, address, 4);
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc, address)));
    }

    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t data) {
        at(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, address, 4, data);
    }

    void write_scalar(std::uint32_t pc, std::uint32_t address, __m128 data) {
        write(pc, address, physics_step_detail::u(_mm_cvtss_f32(data)));
    }
};

} // namespace halo2::native_tu15_marker_weighted_center
