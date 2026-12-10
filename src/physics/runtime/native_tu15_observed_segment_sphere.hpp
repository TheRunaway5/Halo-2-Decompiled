#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_segment_sphere {
using namespace native_tu15_weapon_reload;

template<class State>
void test(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &start = frame.gp[eax], &center = frame.gp[ecx], &displacement = frame.gp[edx];
    auto &stack = frame.gp[esp];
    auto &x = state.xmm;
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(pc, address)));
    };
    const auto finish = [&](std::uint32_t select, std::uint32_t cleanup, std::uint32_t ret,
                            unsigned width, bool accepted) {
        frame.at(select);
        state.set(eax, accepted ? 1u : flags.logic(0u, width), width);
        frame.at(cleanup);
        stack = flags.plus(stack, 12u, 4);
        frame.finish(ret, 4u);
    };
    const auto offset = [&](unsigned lane, unsigned component, std::uint32_t center_pc, std::uint32_t start_pc) {
        x[lane] = scalar(center_pc, center + component);
        x[lane] = _mm_sub_ss(x[lane], scalar(start_pc, start + component));
    };

    offset(4, 4u, 0x120fa0u, 0x120fa5u);
    offset(5, 8u, 0x120faau, 0x120fafu);
    offset(3, 0u, 0x120fb4u, 0x120fb8u);
    frame.at(0x120fbcu);
    x[6] = _mm_setzero_ps();
    frame.at(0x120fbfu);
    x[2] = x[5];
    frame.at(0x120fc2u);
    x[2] = _mm_mul_ss(x[2], x[5]);
    frame.at(0x120fc6u);
    x[0] = x[4];
    frame.at(0x120fc9u);
    x[0] = _mm_mul_ss(x[0], x[4]);
    frame.at(0x120fcdu);
    x[2] = _mm_add_ss(x[2], x[0]);
    frame.at(0x120fd1u);
    x[0] = x[3];
    frame.at(0x120fd4u);
    x[0] = _mm_mul_ss(x[0], x[3]);
    frame.at(0x120fd8u);
    x[2] = _mm_add_ss(x[2], x[0]);
    x[0] = scalar(0x120fdcu, stack + 4u);
    frame.at(0x120fe2u);
    x[1] = x[0];
    frame.at(0x120fe5u);
    x[1] = _mm_mul_ss(x[1], x[0]);
    frame.at(0x120fe9u);
    stack = flags.minus(stack, 12u, 4);
    frame.at(0x120fecu);
    x[2] = _mm_sub_ss(x[2], x[1]);
    frame.at(0x120ff0u);
    flags.scalar_compare(x[6], x[2], false);
    frame.at(0x120ff3u);
    if (!flags.cf && !flags.zf) {
        finish(0x120ff5u, 0x120ff7u, 0x120ffau, 1u, true);
        return;
    }

    // Preserve the three scratch publications and reloads used to acquire
    // the segment displacement before testing whether the ray approaches.
    start = frame.read(0x120ffdu, displacement);
    center = frame.read(0x120fffu, displacement + 4u);
    displacement = frame.read(0x121002u, displacement + 8u);
    frame.store(0x121005u, stack + 8u, 4, displacement);
    x[1] = scalar(0x121009u, stack + 8u);
    frame.at(0x12100fu);
    x[0] = x[1];
    frame.at(0x121012u);
    x[0] = _mm_mul_ss(x[0], x[5]);
    frame.store(0x121016u, stack + 4u, 4, center);
    x[5] = scalar(0x12101au, stack + 4u);
    frame.at(0x121020u);
    x[7] = x[5];
    frame.at(0x121023u);
    x[7] = _mm_mul_ss(x[7], x[4]);
    frame.at(0x121027u);
    x[0] = _mm_add_ss(x[0], x[7]);
    frame.store(0x12102bu, stack, 4, start);
    x[4] = scalar(0x12102eu, stack);
    frame.at(0x121033u);
    x[7] = x[4];
    frame.at(0x121036u);
    x[7] = _mm_mul_ss(x[7], x[3]);
    frame.at(0x12103au);
    x[0] = _mm_add_ss(x[0], x[7]);
    frame.at(0x12103eu);
    flags.scalar_compare(x[0], x[6], false);
    frame.at(0x121041u);
    if (!flags.cf) {
        finish(0x121043u, 0x121045u, 0x121048u, 1u, false);
        return;
    }

    // Solve the intersection against the finite segment, keeping the
    // original scalar operation order and the discriminant's strict tests.
    frame.at(0x12104bu);
    x[1] = _mm_mul_ss(x[1], x[1]);
    frame.at(0x12104fu);
    x[3] = x[5];
    frame.at(0x121052u);
    x[3] = _mm_mul_ss(x[3], x[5]);
    frame.at(0x121056u);
    x[1] = _mm_add_ss(x[1], x[3]);
    frame.at(0x12105au);
    x[3] = x[4];
    frame.at(0x12105du);
    x[3] = _mm_mul_ss(x[3], x[4]);
    frame.at(0x121061u);
    x[1] = _mm_add_ss(x[1], x[3]);
    frame.at(0x121065u);
    x[3] = x[0];
    frame.at(0x121068u);
    x[4] = x[1];
    frame.at(0x12106bu);
    x[3] = _mm_mul_ss(x[3], x[0]);
    frame.at(0x12106fu);
    x[4] = _mm_mul_ss(x[4], x[2]);
    frame.at(0x121073u);
    x[3] = _mm_sub_ss(x[3], x[4]);
    frame.at(0x121077u);
    flags.scalar_compare(x[6], x[3], false);
    frame.at(0x12107au);
    if (!flags.cf) {
        finish(0x121043u, 0x121045u, 0x121048u, 1u, false);
        return;
    }

    frame.at(0x12107cu);
    x[2] = x[6];
    frame.at(0x12107fu);
    x[2] = _mm_sub_ss(x[2], x[1]);
    frame.at(0x121083u);
    x[2] = _mm_sub_ss(x[2], x[0]);
    frame.at(0x121087u);
    flags.scalar_compare(x[6], x[2], false);
    frame.at(0x12108au);
    if (!flags.cf && !flags.zf) {
        finish(0x120ff5u, 0x120ff7u, 0x120ffau, 1u, true);
        return;
    }
    frame.at(0x121090u);
    x[0] = x[2];
    frame.at(0x121093u);
    x[0] = _mm_mul_ss(x[0], x[2]);
    frame.at(0x121097u);
    flags.scalar_compare(x[3], x[0], false);
    frame.at(0x12109au);
    if (flags.cf || flags.zf) finish(0x1210a7u, 0x1210a9u, 0x1210acu, 4u, false);
    else finish(0x12109cu, 0x1210a1u, 0x1210a4u, 4u, true);
}

} // namespace halo2::native_tu15_observed_segment_sphere
