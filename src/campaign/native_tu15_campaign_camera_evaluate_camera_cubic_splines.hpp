#pragma once
// Boundary adapter for campaign camera cubic spline evaluation (173050).
// ABI: custom(eax=player_camera_index), RET 0.
#include "campaign/native_tu15_campaign_camera_evaluate_camera_cubic_splines_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_evaluate_camera_cubic_splines_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_evaluate_camera_cubic_splines;
using Outcome = logic::campaign_camera_evaluate_camera_cubic_splines::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_EVALUATE_CAMERA_CUBIC_SPLINES");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_CAMERA_CUBIC_SPLINES");
    return v;
}
enum Branch : unsigned {
    all_expired_zeroed,
    evaluated_within_bounds,
    evaluated_threshold_clamped,
    branch_count,
};
static_assert(unsigned(Outcome::evaluated_threshold_clamped) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera evaluate camera cubic splines"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    Outcome evaluate_camera_cubic_splines() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x20u, 4);
        xmm[6] = _mm_xor_ps(xmm[6], xmm[6]);
        gp[eax] = flags.product(gp[eax], logic::layout::kCameraSlotStride);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x17305cu, logic::globals::kCoeffCubicScale, 4)));
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173064u, logic::globals::kCoeffQuadScale, 4)));
        gp[eax] = flags.plus(gp[eax], logic::globals::kCameraSlotsBase, 4);
        this->push(0x173071u, gp[ebx]);
        gp[ecx] = gp[eax] + logic::layout::kCoeffAOffset;
        gp[edx] = gp[eax] + logic::layout::kCoeffBOffset;
        this->push(0x17307eu, gp[ebp]);
        this->store(0x17307fu, gp[esp] + 0xcu, 4, gp[ecx]);
        this->store(0x173083u, gp[esp] + 0x10u, 4, gp[edx]);
        gp[ecx] = gp[eax] + logic::layout::kCoeffCOffset;
        gp[edx] = gp[eax] + logic::layout::kCoeffDOffset;
        this->push(0x173093u, gp[esi]);
        gp[ebx] = gp[eax] + logic::layout::kOutValuesOffset;
        gp[eax] = flags.plus(gp[eax], logic::layout::kTimersOffset, 4);
        this->push(0x17309fu, gp[edi]);
        this->store(0x1730a0u, gp[esp] + 0x1cu, 4, gp[ecx]);
        this->store(0x1730a4u, gp[esp] + 0x20u, 4, gp[edx]);
        this->store(0x1730a8u, gp[esp] + 0x2cu, 4, gp[eax]);
        this->store(0x1730acu, gp[esp] + 0x10u, 4, gp[eax]);
        this->store(0x1730b0u, gp[esp] + 0x24u, 4, 0u);
        gp[ebp] = logic::globals::kChannelCountsBase;
        gp[esi] = logic::globals::kChannelThresholdsBase;

        bool any_active = false;
        bool any_clamped = false;

        for (;;) {
            gp[eax] = this->read(0x1730d0u, gp[esp] + 0x10u, 4);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1730d4u, gp[eax], 4)));
            xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1730d8u, logic::globals::kCameraDtFloat, 4))));
            flags.scalar_compare(xmm[1], xmm[6], false);
            if (flags.cf || flags.zf) {
                gp[ecx] = sign_ext16(this->read(0x1731cfu, gp[ebp], 2));
                gp[ecx] = flags.shift(gp[ecx], 2u, 4);
                gp[edx] = gp[ecx];
                gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                gp[edi] = gp[ebx];
                while (gp[ecx]) {
                    this->store(0x1731dfu, gp[edi], 4, gp[eax]);
                    const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
                    gp[edi] += delta;
                    --gp[ecx];
                }
                gp[ecx] = gp[edx];
                gp[ecx] = flags.logic(gp[ecx] & 3u, 4);
                while (gp[ecx]) {
                    this->store(0x1731e6u, gp[edi], 1, gp[eax] & 0xffu);
                    const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xffffffffu : 1u;
                    gp[edi] += delta;
                    --gp[ecx];
                }
            } else {
                any_active = true;
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                flags.minus(this->read(0x1730ebu, gp[ebp], 2), gp[ecx] & 0xffffu, 2);
                xmm[2] = xmm[1];
                xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
                xmm[3] = xmm[2];
                xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
                this->store(0x1730fdu, gp[esp] + 0x28u, 4, gp[ecx]);
                if (!flags.zf && (flags.sf == flags.of)) {
                    for (;;) {
                        gp[edx] = this->read(0x173110u, gp[esp] + 0x14u, 4);
                        gp[eax] = sign_ext16(gp[ecx]);
                        gp[eax] = flags.shift(gp[eax], 2u, 4);
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x17311au, gp[eax] + gp[edx], 4)));
                        gp[edx] = this->read(0x17311fu, gp[esp] + 0x18u, 4);
                        xmm[6] = _mm_set_ss(as_f32(this->read(0x173123u, gp[eax] + gp[edx], 4)));
                        gp[edx] = this->read(0x173128u, gp[esp] + 0x1cu, 4);
                        xmm[6] = _mm_mul_ss(xmm[6], xmm[2]);
                        xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
                        xmm[0] = _mm_add_ss(xmm[0], xmm[6]);
                        xmm[6] = _mm_set_ss(as_f32(this->read(0x173140u, gp[eax] + gp[edx], 4)));
                        gp[edx] = this->read(0x173145u, gp[esp] + 0x20u, 4);
                        xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
                        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x17314du, logic::globals::kCoeffLinearScale, 4))));
                        xmm[0] = _mm_add_ss(xmm[0], xmm[6]);
                        xmm[6] = _mm_set_ss(as_f32(this->read(0x173159u, gp[eax] + gp[edx], 4)));
                        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x17315eu, logic::globals::kCoeffConstScale, 4))));
                        xmm[0] = _mm_add_ss(xmm[0], xmm[6]);
                        xmm[6] = _mm_xor_ps(xmm[6], xmm[6]);
                        this->store(0x17316du, gp[eax] + gp[ebx], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x173172u, gp[esi], 4))), false);
                        bool exceeded = (!flags.cf && !flags.zf);
                        if (!exceeded) {
                            xmm[7] = xmm[6];
                            xmm[7] = _mm_sub_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x17317au, gp[esi], 4))));
                            flags.scalar_compare(xmm[7], xmm[0], false);
                            exceeded = (!flags.cf && !flags.zf);
                        }
                        if (exceeded) {
                            any_clamped = true;
                            gp[ecx] = this->read(0x173183u, gp[esp] + 0x2cu, 4);
                            gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
                            gp[edi] = logic::layout::kChannelCount;
                            for (;;) {
                                flags.minus(gp[edx], this->read(0x173190u, gp[esp] + 0x24u, 4), 4);
                                if (!flags.zf) {
                                    gp[eax] = this->read(0x173196u, gp[esp] + 0x10u, 4);
                                    xmm[0] = _mm_set_ss(as_f32(this->read(0x17319au, gp[ecx], 4)));
                                    flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x17319eu, gp[eax], 4))), true);
                                    set_high_byte(gp[eax], flags.bits() | 2u);
                                    flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
                                    if (!flags.pf) {
                                        this->store(0x1731a7u, gp[ecx], 4, bits_f32(_mm_cvtss_f32(xmm[6])));
                                    }
                                }
                                gp[edx] = flags.increment(gp[edx], 4, false);
                                gp[ecx] = flags.plus(gp[ecx], 4u, 4);
                                gp[edi] = flags.increment(gp[edi], 4, true);
                                if (flags.zf) break;
                            }
                            gp[ecx] = this->read(0x1731b2u, gp[esp] + 0x10u, 4);
                            this->store(0x1731b6u, gp[ecx], 4, bits_f32(_mm_cvtss_f32(xmm[6])));
                            gp[ecx] = this->read(0x1731bau, gp[esp] + 0x28u, 4);
                        }
                        gp[ecx] = flags.increment(gp[ecx], 4, false);
                        flags.minus(gp[ecx] & 0xffffu, this->read(0x1731bfu, gp[ebp], 2), 2);
                        this->store(0x1731c3u, gp[esp] + 0x28u, 4, gp[ecx]);
                        if (flags.sf == flags.of) break;
                    }
                }
            }

            gp[eax] = sign_ext16(this->read(0x1731e8u, gp[ebp], 2));
            gp[ecx] = this->read(0x1731ecu, gp[esp] + 0x14u, 4);
            gp[edi] = this->read(0x1731f0u, gp[esp] + 0x18u, 4);
            gp[edx] = this->read(0x1731f4u, gp[esp] + 0x1cu, 4);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            gp[edi] = flags.plus(gp[edi], gp[eax], 4);
            this->store(0x1731ffu, gp[esp] + 0x14u, 4, gp[ecx]);
            gp[ecx] = this->read(0x173203u, gp[esp] + 0x20u, 4);
            gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            gp[ebx] = flags.plus(gp[ebx], gp[eax], 4);
            gp[eax] = this->read(0x17320du, gp[esp] + 0x10u, 4);
            this->store(0x173211u, gp[esp] + 0x18u, 4, gp[edi]);
            gp[edi] = this->read(0x173215u, gp[esp] + 0x24u, 4);
            gp[eax] = flags.plus(gp[eax], 4u, 4);
            gp[edi] = flags.increment(gp[edi], 4, false);
            gp[esi] = flags.plus(gp[esi], 4u, 4);
            gp[ebp] = flags.plus(gp[ebp], 2u, 4);
            flags.minus(gp[esi], logic::globals::kChannelThresholdsEnd, 4);
            this->store(0x173229u, gp[esp] + 0x1cu, 4, gp[edx]);
            this->store(0x17322du, gp[esp] + 0x20u, 4, gp[ecx]);
            this->store(0x173231u, gp[esp] + 0x10u, 4, gp[eax]);
            this->store(0x173235u, gp[esp] + 0x24u, 4, gp[edi]);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x17323fu);
        gp[esi] = this->pop(0x173240u);
        gp[ebp] = this->pop(0x173241u);
        gp[ebx] = this->pop(0x173242u);
        gp[esp] = flags.plus(gp[esp], 0x20u, 4);
        this->ret(0x173246u, 0u);
        this->publish(0x173246u);
        if (any_clamped) return Outcome::evaluated_threshold_clamped;
        if (any_active) return Outcome::evaluated_within_bounds;
        return Outcome::all_expired_zeroed;
    }
    void run() { this->reached(unsigned(evaluate_camera_cubic_splines())); }
};

template<class State, class Reference>
bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x173050u, 0x173246u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_campaign_camera_evaluate_camera_cubic_splines_detail
