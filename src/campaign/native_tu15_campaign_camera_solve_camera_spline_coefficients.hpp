#pragma once
// Boundary adapter for campaign camera spline coefficient solver (172D70).
// ABI: stdcall(uint32 player_camera_index), RET 4.
#include "campaign/native_tu15_campaign_camera_solve_camera_spline_coefficients_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_solve_camera_spline_coefficients_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_solve_camera_spline_coefficients;
using Outcome = logic::campaign_camera_solve_camera_spline_coefficients::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_SOLVE_CAMERA_SPLINE_COEFFICIENTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_SOLVE_CAMERA_SPLINE_COEFFICIENTS");
    return v;
}
enum Branch : unsigned {
    all_channels_skipped,
    solved_standard,
    solved_with_channel0_bias,
    branch_count,
};
static_assert(unsigned(Outcome::solved_with_channel0_bias) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera solve camera spline coefficients"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome solve_camera_spline_coefficients() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x24u, 4);
        this->push(0x172d73u, gp[ebx]);
        this->push(0x172d74u, gp[ebp]);
        gp[ebp] = this->read(0x172d75u, gp[esp] + 0x30u, 4);
        gp[ebp] = flags.product(gp[ebp], logic::layout::kCameraSlotStride);
        gp[ebp] = flags.plus(gp[ebp], logic::globals::kCameraSlotsBase, 4);
        gp[eax] = gp[ebp] + 0x1e8u;
        this->store(0x172d8bu, gp[esp] + 0x30u, 4, gp[eax]);
        gp[eax] = gp[ebp] + 0x284u;
        this->store(0x172d95u, gp[esp] + 0x14u, 4, gp[eax]);
        gp[ecx] = gp[ebp] + 0x21cu;
        gp[edx] = gp[ebp] + 0x250u;
        this->push(0x172da5u, gp[esi]);
        gp[eax] = gp[ebp] + 0x9cu;
        this->store(0x172dacu, gp[esp] + 0xcu, 4, gp[ecx]);
        this->store(0x172db0u, gp[esp] + 0x10u, 4, gp[edx]);
        gp[ecx] = gp[ebp] + 0x2b8u;
        gp[edx] = gp[ebp] + 0x2ecu;
        this->store(0x172dc0u, gp[esp] + 0x20u, 4, gp[eax]);
        this->push(0x172dc4u, gp[edi]);
        gp[eax] = gp[ebp] + 0x8u;
        gp[edi] = gp[ebp] + 0x1b4u;
        gp[esi] = gp[ebp] + 0x320u;
        gp[ebx] = gp[ebp] + 0x180u;
        this->store(0x172ddau, gp[esp] + 0x18u, 4, gp[ecx]);
        this->store(0x172ddeu, gp[esp] + 0x20u, 4, gp[edx]);
        this->call(0x172de2u, 0x172de7u, logic::kPrepareCameraSlotTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kPrepareCameraSlotTarget, 0x172de2u); });

        gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
        this->store(0x172de9u, gp[esp] + 0x2cu, 4, gp[ecx]);

        bool any_solved = false;
        bool any_bias = false;
        for (;;) {
            flags.logic(this->read(0x172df0u, gp[ebp] + 0x8u, 1) & 1u, 1);
            if (!flags.zf) {
                gp[eax] = this->read(0x172dfau, gp[esp] + 0x24u, 4);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x172dfeu, gp[eax], 4)));
                flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x172e02u, logic::globals::kCameraDtFloat, 4))), false);
                if (!flags.cf && !flags.zf) {
                    xmm[4] = _mm_set_ss(as_f32(this->read(0x172e0fu, logic::globals::kFloatOne, 4)));
                    xmm[4] = _mm_div_ss(xmm[4], xmm[0]);
                    xmm[1] = xmm[4];
                    xmm[1] = _mm_mul_ss(xmm[1], xmm[4]);
                    xmm[0] = xmm[1];
                    xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
                    gp[edx] = sign_ext16(gp[ecx]);
                    xmm[2] = xmm[0];
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                    flags.minus(this->read(0x172e31u, logic::globals::kChannelCountsBase + gp[edx] * 2u, 2), gp[eax] & 0xffffu, 2);
                    xmm[2] = _mm_mul_ss(xmm[2], xmm[4]);
                    xmm[3] = xmm[2];
                    xmm[3] = _mm_mul_ss(xmm[3], xmm[4]);
                    this->store(0x172e44u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
                    this->store(0x172e4au, gp[esp] + 0x28u, 4, gp[eax]);
                    if (!flags.zf && (flags.sf == flags.of)) {
                        any_solved = true;
                        bool first_iter = true;
                        for (;;) {
                            if (!first_iter) {
                                xmm[3] = _mm_set_ss(as_f32(this->read(0x172e56u, gp[esp] + 0x30u, 4)));
                            }
                            first_iter = false;
                            gp[ecx] = this->read(0x172e60u, gp[esp] + 0x38u, 4);
                            gp[edx] = this->read(0x172e64u, gp[esp] + 0x10u, 4);
                            gp[eax] = sign_ext16(gp[eax]);
                            xmm[6] = _mm_set_ss(as_f32(this->read(0x172e6bu, gp[esi] + gp[eax] * 4u, 4)));
                            xmm[5] = _mm_set_ss(as_f32(this->read(0x172e70u, gp[edi] + gp[eax] * 4u, 4)));
                            xmm[6] = _mm_mul_ss(xmm[6], xmm[3]);
                            xmm[3] = _mm_set_ss(as_f32(this->read(0x172e79u, gp[ebx] + gp[eax] * 4u, 4)));
                            xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x172e7eu, logic::globals::kCoeffConstA, 4))));
                            xmm[3] = _mm_mul_ss(xmm[3], xmm[2]);
                            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x172e8au, logic::globals::kCoeffConstB, 4))));
                            xmm[6] = _mm_add_ss(xmm[6], xmm[3]);
                            xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
                            xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172e9au, logic::globals::kCoeffConstC, 4))));
                            xmm[5] = _mm_sub_ss(xmm[5], xmm[6]);
                            this->store(0x172ea6u, gp[ecx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

                            xmm[3] = _mm_set_ss(as_f32(this->read(0x172eabu, gp[esi] + gp[eax] * 4u, 4)));
                            xmm[5] = _mm_set_ss(as_f32(this->read(0x172eb0u, gp[ebx] + gp[eax] * 4u, 4)));
                            gp[ecx] = this->read(0x172eb5u, gp[esp] + 0x14u, 4);
                            xmm[3] = _mm_mul_ss(xmm[3], xmm[2]);
                            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x172ebdu, logic::globals::kCoeffConstD, 4))));
                            xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
                            xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172ec9u, logic::globals::kCoeffConstE, 4))));
                            xmm[3] = _mm_add_ss(xmm[3], xmm[5]);
                            xmm[5] = _mm_set_ss(as_f32(this->read(0x172ed5u, gp[edi] + gp[eax] * 4u, 4)));
                            xmm[5] = _mm_mul_ss(xmm[5], xmm[1]);
                            xmm[3] = _mm_sub_ss(xmm[3], xmm[5]);
                            this->store(0x172ee2u, gp[edx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));

                            xmm[5] = _mm_set_ss(as_f32(this->read(0x172ee7u, gp[esi] + gp[eax] * 4u, 4)));
                            xmm[6] = _mm_set_ss(as_f32(this->read(0x172eecu, gp[ebx] + gp[eax] * 4u, 4)));
                            xmm[3] = _mm_set_ss(as_f32(this->read(0x172ef1u, gp[edi] + gp[eax] * 4u, 4)));
                            gp[edx] = this->read(0x172ef6u, gp[esp] + 0x1cu, 4);
                            xmm[3] = _mm_mul_ss(xmm[3], xmm[4]);
                            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x172efeu, logic::globals::kCoeffConstC, 4))));
                            xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
                            xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172f0au, logic::globals::kCoeffConstF, 4))));
                            xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
                            xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x172f16u, logic::globals::kCoeffConstG, 4))));
                            xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                            xmm[3] = _mm_sub_ss(xmm[3], xmm[5]);
                            this->store(0x172f26u, gp[ecx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));

                            xmm[3] = _mm_xor_ps(xmm[3], xmm[3]);
                            gp[ecx] = this->read(0x172f2eu, gp[esp] + 0x18u, 4);
                            this->store(0x172f32u, gp[edx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
                            this->store(0x172f37u, gp[ecx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
                            gp[ecx] = this->read(0x172f3cu, gp[esp] + 0x20u, 4);
                            gp[edx] = this->read(0x172f40u, gp[esi] + gp[eax] * 4u, 4);
                            this->store(0x172f43u, gp[ecx] + gp[eax] * 4u, 4, gp[edx]);

                            gp[ecx] = this->read(0x172f46u, gp[esp] + 0x2cu, 4);
                            flags.logic((gp[ecx] & 0xffffu) & (gp[ecx] & 0xffffu), 2);
                            if (flags.zf) {
                                set_low_byte(gp[edx], this->read(0x172f53u, gp[ebp] + 0xb6u, 1));
                                flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
                                if (flags.zf) {
                                    any_bias = true;
                                    xmm[3] = _mm_set_ss(as_f32(this->read(0x172f5du, gp[ebp] + 0x4cu + gp[eax] * 4u, 4)));
                                    gp[edx] = this->read(0x172f63u, gp[esp] + 0x38u, 4);
                                    xmm[6] = _mm_set_ss(as_f32(this->read(0x172f67u, gp[edx] + gp[eax] * 4u, 4)));
                                    xmm[5] = xmm[3];
                                    xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
                                    xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172f73u, logic::globals::kCoeffConstB, 4))));
                                    xmm[6] = _mm_sub_ss(xmm[6], xmm[5]);
                                    this->store(0x172f7fu, gp[edx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
                                    gp[edx] = this->read(0x172f84u, gp[esp] + 0x10u, 4);
                                    xmm[5] = xmm[3];
                                    xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
                                    xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172f8fu, logic::globals::kCoeffConstH, 4))));
                                    xmm[5] = _mm_add_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172f97u, gp[edx] + gp[eax] * 4u, 4))));
                                    this->store(0x172f9cu, gp[edx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                                    gp[edx] = this->read(0x172fa1u, gp[esp] + 0x14u, 4);
                                    xmm[6] = _mm_set_ss(as_f32(this->read(0x172fa5u, gp[edx] + gp[eax] * 4u, 4)));
                                    xmm[5] = xmm[3];
                                    xmm[5] = _mm_mul_ss(xmm[5], xmm[1]);
                                    xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x172fb1u, logic::globals::kCoeffConstA, 4))));
                                    xmm[6] = _mm_sub_ss(xmm[6], xmm[5]);
                                    this->store(0x172fbdu, gp[edx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
                                    gp[edx] = this->read(0x172fc2u, gp[esp] + 0x18u, 4);
                                    xmm[5] = _mm_set_ss(as_f32(this->read(0x172fc6u, gp[edx] + gp[eax] * 4u, 4)));
                                    xmm[5] = _mm_add_ss(xmm[5], xmm[3]);
                                    this->store(0x172fcfu, gp[edx] + gp[eax] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                                }
                            }

                            gp[eax] = this->read(0x172fd4u, gp[esp] + 0x28u, 4);
                            gp[edx] = sign_ext16(gp[ecx]);
                            gp[eax] = flags.increment(gp[eax], 4, false);
                            flags.minus(gp[eax] & 0xffffu, this->read(0x172fdcu, logic::globals::kChannelCountsBase + gp[edx] * 2u, 2), 2);
                            this->store(0x172fe4u, gp[esp] + 0x28u, 4, gp[eax]);
                            if (flags.sf == flags.of) break;
                        }
                    }
                }
            }

            gp[edx] = sign_ext16(gp[ecx]);
            gp[eax] = sign_ext16(this->read(0x172ff1u, logic::globals::kChannelCountsBase + gp[edx] * 2u, 2));
            gp[edx] = this->read(0x172ff9u, gp[esp] + 0x38u, 4);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            this->store(0x173002u, gp[esp] + 0x38u, 4, gp[edx]);
            this->store(0x173006u, gp[esp] + 0x10u, 4, flags.plus(this->read(0x173006u, gp[esp] + 0x10u, 4), gp[eax], 4));
            this->store(0x17300au, gp[esp] + 0x14u, 4, flags.plus(this->read(0x17300au, gp[esp] + 0x14u, 4), gp[eax], 4));
            this->store(0x17300eu, gp[esp] + 0x1cu, 4, flags.plus(this->read(0x17300eu, gp[esp] + 0x1cu, 4), gp[eax], 4));
            this->store(0x173012u, gp[esp] + 0x18u, 4, flags.plus(this->read(0x173012u, gp[esp] + 0x18u, 4), gp[eax], 4));
            gp[edx] = this->read(0x173016u, gp[esp] + 0x20u, 4);
            gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            gp[edi] = flags.plus(gp[edi], gp[eax], 4);
            gp[esi] = flags.plus(gp[esi], gp[eax], 4);
            gp[ebx] = flags.plus(gp[ebx], gp[eax], 4);
            gp[eax] = this->read(0x173022u, gp[esp] + 0x24u, 4);
            gp[eax] = flags.plus(gp[eax], 4u, 4);
            gp[ecx] = flags.increment(gp[ecx], 4, false);
            flags.minus(gp[ecx] & 0xffffu, logic::layout::kChannelCount, 2);
            this->store(0x17302eu, gp[esp] + 0x20u, 4, gp[edx]);
            this->store(0x173032u, gp[esp] + 0x24u, 4, gp[eax]);
            this->store(0x173036u, gp[esp] + 0x2cu, 4, gp[ecx]);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x173040u);
        gp[esi] = this->pop(0x173041u);
        gp[ebp] = this->pop(0x173042u);
        gp[ebx] = this->pop(0x173043u);
        gp[esp] = flags.plus(gp[esp], 0x24u, 4);
        this->ret(0x173047u, 4u);
        this->publish(0x173047u);
        if (any_bias) return Outcome::solved_with_channel0_bias;
        if (any_solved) return Outcome::solved_standard;
        return Outcome::all_channels_skipped;
    }

    void run() { this->reached(unsigned(solve_camera_spline_coefficients())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x172d70u, 0x173047u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_solve_camera_spline_coefficients_detail
