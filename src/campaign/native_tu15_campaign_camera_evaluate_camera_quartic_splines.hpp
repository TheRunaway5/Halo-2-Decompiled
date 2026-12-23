#pragma once
// Boundary adapter for campaign camera quartic spline evaluation (173250).
// ABI: custom(eax=player_camera_index), RET 0.
#include "campaign/native_tu15_campaign_camera_evaluate_camera_quartic_splines_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_evaluate_camera_quartic_splines_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_evaluate_camera_quartic_splines;
using Outcome = logic::campaign_camera_evaluate_camera_quartic_splines::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_EVALUATE_CAMERA_QUARTIC_SPLINES");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_CAMERA_QUARTIC_SPLINES");
    return v;
}
enum Branch : unsigned {
    evaluated_active_splines,
    expired_zeroed,
    expired_velocity_scaled,
    expired_untouched,
    branch_count,
};
static_assert(unsigned(Outcome::expired_untouched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera evaluate camera quartic splines"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome evaluate_camera_quartic_splines() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x28u, 4);
        fp.push(static_cast<long double>(as_f32(this->read(0x173253u, logic::globals::kCameraDtFloat, 4))));
        fp.status &= ~0x200u;
        xmm[5] = _mm_xor_ps(xmm[5], xmm[5]);
        fp.st(0) = physics_solver_detail::divide(
            static_cast<long double>(std::bit_cast<double>(this->read64(0x17325cu, logic::globals::kDoubleOneConst))),
            fp.st(0));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x173262u, logic::globals::kQuarticScale4, 4)));
        this->push(0x17326au, gp[ebx]);
        gp[ebx] = gp[eax];
        this->push(0x17326du, gp[ebp]);
        this->push(0x17326eu, gp[esi]);
        this->push(0x17326fu, gp[edi]);
        this->store(0x173270u, gp[esp] + 0x34u, 4, logic::layout::kChannelCount);
        gp[ebx] = flags.product(gp[ebx], logic::layout::kCameraSlotStride);
        this->store(0x17327eu, gp[esp] + 0x2cu, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.pop();
        xmm[6] = _mm_set_ss(as_f32(this->read(0x173282u, gp[esp] + 0x2cu, 4)));
        gp[ebx] = flags.plus(gp[ebx], logic::globals::kCameraSlotsBase, 4);

        gp[eax] = gp[ebx] + 0x320u;
        this->store(0x173294u, gp[esp] + 0x10u, 4, gp[eax]);
        gp[edx] = gp[ebx] + 0x250u;
        gp[ecx] = gp[ebx] + 0x21cu;
        gp[eax] = gp[ebx] + 0x284u;
        this->store(0x1732aau, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = gp[ebx] + 0x9cu;
        this->store(0x1732b4u, gp[esp] + 0x14u, 4, gp[ecx]);
        this->store(0x1732b8u, gp[esp] + 0x1cu, 4, gp[eax]);
        gp[edi] = gp[ebx] + 0x1e8u;
        gp[ecx] = gp[ebx] + 0x2b8u;
        gp[eax] = gp[ebx] + 0x94u;
        this->store(0x1732ceu, gp[esp] + 0x24u, 4, gp[edx]);
        gp[esi] = gp[ebx] + 0x180u;
        this->store(0x1732d8u, gp[esp] + 0x30u, 4, gp[edi]);
        this->store(0x1732dcu, gp[esp] + 0x20u, 4, gp[ecx]);
        this->store(0x1732e0u, gp[esp] + 0x28u, 4, gp[eax]);
        gp[edx] = logic::globals::kChannelCountsBase;

        Outcome outcome = Outcome::expired_untouched;
        for (;;) {
            gp[ecx] = this->read(0x1732f0u, gp[esp] + 0x24u, 4);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1732f4u, gp[ecx], 4)));
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1732f8u, logic::globals::kCameraDtFloat, 4))));
            flags.scalar_compare(xmm[0], xmm[5], false);
            if (!flags.cf && !flags.zf) {
                outcome = Outcome::evaluated_active_splines;
                xmm[1] = xmm[0];
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                xmm[2] = xmm[1];
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                flags.minus(this->read(0x173315u, gp[edx], 2), gp[ecx] & 0xffffu, 2);
                xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                xmm[3] = xmm[2];
                xmm[3] = _mm_mul_ss(xmm[3], xmm[0]);
                if (!flags.zf && (flags.sf == flags.of)) {
                    for (;;) {
                        gp[ebp] = this->read(0x173330u, gp[esp] + 0x14u, 4);
                        gp[eax] = sign_ext16(gp[ecx]);
                        gp[eax] = flags.shift(gp[eax], 2u, 4);
                        xmm[6] = _mm_set_ss(as_f32(this->read(0x17333au, gp[eax] + gp[ebp], 4)));
                        xmm[5] = _mm_set_ss(as_f32(this->read(0x17333fu, gp[eax] + gp[edi], 4)));
                        gp[ebp] = this->read(0x173344u, gp[esp] + 0x18u, 4);
                        xmm[6] = _mm_mul_ss(xmm[6], xmm[2]);
                        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x17334cu, logic::globals::kQuarticScale3, 4))));
                        xmm[5] = _mm_mul_ss(xmm[5], xmm[3]);
                        xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
                        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                        xmm[6] = _mm_set_ss(as_f32(this->read(0x173360u, gp[eax] + gp[ebp], 4)));
                        gp[ebp] = this->read(0x173365u, gp[esp] + 0x1cu, 4);
                        xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
                        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x17336du, logic::globals::kQuarticScale2, 4))));
                        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                        xmm[6] = _mm_set_ss(as_f32(this->read(0x173379u, gp[eax] + gp[ebp], 4)));
                        gp[ebp] = this->read(0x17337eu, gp[esp] + 0x20u, 4);
                        xmm[6] = _mm_mul_ss(xmm[6], xmm[0]);
                        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x173386u, logic::globals::kQuarticScale1, 4))));
                        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                        xmm[5] = _mm_add_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x173392u, gp[eax] + gp[ebp], 4))));
                        gp[ecx] = flags.increment(gp[ecx], 4, false);
                        this->store(0x173398u, gp[eax] + gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                        flags.minus(gp[ecx] & 0xffffu, this->read(0x17339du, gp[edx], 2), 2);
                        if (flags.sf == flags.of) break;
                    }
                    xmm[6] = _mm_set_ss(as_f32(this->read(0x1733a2u, gp[esp] + 0x2cu, 4)));
                    xmm[5] = _mm_xor_ps(xmm[5], xmm[5]);
                }
            } else {
                gp[eax] = this->read(0x1733adu, gp[ebx] + 0x8u, 4);
                gp[ecx] = gp[eax];
                gp[ecx] = flags.logic(gp[ecx] & 1u, 4);
                bool do_zero = false;
                if (!flags.zf) {
                    gp[ebp] = this->read(0x1733b7u, gp[esp] + 0x28u, 4);
                    flags.logic(this->read(0x1733bbu, gp[ebp], 1) & 2u, 1);
                    if (!flags.zf) {
                        do_zero = true;
                    } else {
                        flags.logic((gp[eax] & 0xffu) & 8u, 1);
                        if (!flags.zf) do_zero = true;
                    }
                }
                if (do_zero) {
                    if (outcome != Outcome::evaluated_active_splines) outcome = Outcome::expired_zeroed;
                    gp[ecx] = sign_ext16(this->read(0x1733c5u, gp[edx], 2));
                    gp[ecx] = flags.shift(gp[ecx], 2u, 4);
                    gp[ebp] = gp[ecx];
                    gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                    gp[edi] = gp[esi];
                    while (gp[ecx]) {
                        this->store(0x1733d4u, gp[edi], 4, gp[eax]);
                        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
                        gp[edi] += delta;
                        --gp[ecx];
                    }
                    gp[ecx] = gp[ebp];
                    gp[ecx] = flags.logic(gp[ecx] & 3u, 4);
                    while (gp[ecx]) {
                        this->store(0x1733dbu, gp[edi], 1, gp[eax] & 0xffu);
                        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xffffffffu : 1u;
                        gp[edi] += delta;
                        --gp[ecx];
                    }
                    gp[edi] = this->read(0x1733ddu, gp[esp] + 0x30u, 4);
                } else {
                    flags.logic(gp[ecx] & gp[ecx], 4);
                    if (!flags.zf) {
                        gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                        flags.minus(this->read(0x1733e9u, gp[edx], 2), gp[ecx] & 0xffffu, 2);
                        if (!flags.zf && (flags.sf == flags.of)) {
                            if (outcome != Outcome::evaluated_active_splines) outcome = Outcome::expired_velocity_scaled;
                            gp[ebp] = this->read(0x1733eeu, gp[esp] + 0x10u, 4);
                            for (;;) {
                                gp[eax] = sign_ext16(gp[ecx]);
                                gp[eax] = flags.shift(gp[eax], 2u, 4);
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x1733f8u, gp[eax] + gp[ebp], 4)));
                                xmm[0] = _mm_mul_ss(xmm[0], xmm[6]);
                                xmm[1] = xmm[5];
                                xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                                gp[ecx] = flags.increment(gp[ecx], 4, false);
                                this->store(0x173409u, gp[eax] + gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                                flags.minus(gp[ecx] & 0xffffu, this->read(0x17340eu, gp[edx], 2), 2);
                                if (flags.sf == flags.of) break;
                            }
                        }
                    }
                }
            }

            gp[eax] = sign_ext16(this->read(0x173413u, gp[edx], 2));
            gp[ecx] = this->read(0x173416u, gp[esp] + 0x10u, 4);
            gp[ebp] = this->read(0x17341au, gp[esp] + 0x14u, 4);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            gp[ebp] = flags.plus(gp[ebp], gp[eax], 4);
            this->store(0x173425u, gp[esp] + 0x10u, 4, gp[ecx]);
            gp[ecx] = this->read(0x173429u, gp[esp] + 0x18u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            this->store(0x17342fu, gp[esp] + 0x14u, 4, gp[ebp]);
            gp[ebp] = this->read(0x173433u, gp[esp] + 0x1cu, 4);
            gp[ebp] = flags.plus(gp[ebp], gp[eax], 4);
            gp[edi] = flags.plus(gp[edi], gp[eax], 4);
            gp[esi] = flags.plus(gp[esi], gp[eax], 4);
            this->store(0x17343du, gp[esp] + 0x18u, 4, gp[ecx]);
            gp[ecx] = this->read(0x173441u, gp[esp] + 0x20u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            gp[eax] = this->read(0x173447u, gp[esp] + 0x24u, 4);
            gp[eax] = flags.plus(gp[eax], 4u, 4);
            this->store(0x17344eu, gp[esp] + 0x1cu, 4, gp[ebp]);
            gp[ebp] = this->read(0x173452u, gp[esp] + 0x28u, 4);
            this->store(0x173456u, gp[esp] + 0x24u, 4, gp[eax]);
            gp[eax] = this->read(0x17345au, gp[esp] + 0x34u, 4);
            gp[ebp] = flags.increment(gp[ebp], 4, false);
            gp[edx] = flags.plus(gp[edx], 2u, 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            this->store(0x173463u, gp[esp] + 0x30u, 4, gp[edi]);
            this->store(0x173467u, gp[esp] + 0x20u, 4, gp[ecx]);
            this->store(0x17346bu, gp[esp] + 0x28u, 4, gp[ebp]);
            this->store(0x17346fu, gp[esp] + 0x34u, 4, gp[eax]);
            if (flags.zf) break;
        }

        gp[edi] = this->pop(0x173479u);
        gp[esi] = this->pop(0x17347au);
        gp[ebp] = this->pop(0x17347bu);
        gp[ebx] = this->pop(0x17347cu);
        gp[esp] = flags.plus(gp[esp], 0x28u, 4);
        this->ret(0x173480u, 0u);
        this->publish(0x173480u);
        return outcome;
    }

    void run() { this->reached(unsigned(evaluate_camera_quartic_splines())); }
};

template<class State, class Reference>
bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x173250u, 0x173480u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_campaign_camera_evaluate_camera_quartic_splines_detail
