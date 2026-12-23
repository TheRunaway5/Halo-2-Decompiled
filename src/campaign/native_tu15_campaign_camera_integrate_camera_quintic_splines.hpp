#pragma once
// Boundary adapter for campaign camera quintic spline integration (173490).
// ABI: custom(eax=player_camera_index), RET 0.
#include "campaign/native_tu15_campaign_camera_integrate_camera_quintic_splines_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_integrate_camera_quintic_splines_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_integrate_camera_quintic_splines;
using Outcome = logic::campaign_camera_integrate_camera_quintic_splines::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_INTEGRATE_CAMERA_QUINTIC_SPLINES");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_INTEGRATE_CAMERA_QUINTIC_SPLINES");
    return v;
}
enum Branch : unsigned {
    snapped_and_orthonormal,
    splined_and_orthonormal,
    reorthogonalized,
    branch_count,
};
static_assert(unsigned(Outcome::reorthogonalized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera integrate camera quintic splines"}; return v; }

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

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }
    void fp_push(std::uint32_t pc, long double val) {
        if (this->cursor) *this->cursor = pc;
        this->s.fp.push(val);
        this->s.fp.status &= ~0x200u;
    }

    Outcome integrate_camera_quintic_splines() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x5cu, 4);
        this->push(0x173493u, gp[ebx]);
        this->push(0x173494u, gp[ebp]);
        this->push(0x173495u, gp[esi]);
        this->push(0x173496u, gp[edi]);
        gp[edi] = gp[eax];
        gp[edi] = flags.product(gp[edi], logic::layout::kCameraSlotStride);
        gp[edi] = flags.plus(gp[edi], logic::globals::kCameraSlotsBase, 4);
        gp[eax] = gp[edi] + 0xcu;
        gp[ecx] = gp[edi] + 0x1e8u;
        this->store(0x1734aeu, gp[esp] + 0x10u, 4, gp[eax]);
        this->store(0x1734b2u, gp[esp] + 0x14u, 4, gp[ecx]);
        gp[eax] = gp[edi] + 0x21cu;
        gp[ecx] = gp[edi] + 0x250u;
        this->store(0x1734c2u, gp[esp] + 0x18u, 4, gp[eax]);
        this->store(0x1734c6u, gp[esp] + 0x1cu, 4, gp[ecx]);
        gp[eax] = gp[edi] + 0x284u;
        gp[ecx] = gp[edi] + 0x2b8u;
        this->store(0x1734d6u, gp[esp] + 0x20u, 4, gp[eax]);
        this->store(0x1734dau, gp[esp] + 0x24u, 4, gp[ecx]);
        gp[ebx] = gp[edi] + 0x180u;
        gp[eax] = gp[edi] + 0x2ecu;
        gp[ecx] = gp[edi] + 0x9cu;
        gp[esi] = flags.logic(gp[esi] ^ gp[esi], 4);
        gp[edx] = gp[edi] + 0x10cu;
        gp[ebp] = gp[esp] + 0x38u;
        this->store(0x1734fcu, gp[esp] + 0x34u, 4, gp[ebx]);
        this->store(0x173500u, gp[esp] + 0x28u, 4, gp[eax]);
        this->store(0x173504u, gp[esp] + 0x2cu, 4, gp[ecx]);
        this->store(0x173508u, gp[esp] + 0x30u, 4, gp[esi]);

        bool any_splined = false;
        for (;;) {
            gp[eax] = this->read(0x173510u, gp[esp] + 0x2cu, 4);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173514u, gp[eax], 4)));
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173518u, logic::globals::kCameraDtFloat, 4))));
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            flags.scalar_compare(xmm[0], xmm[1], false);
            bool did_snap = false;
            if (flags.cf || flags.zf) {
                flags.logic(this->read(0x173528u, gp[edi] + 0x8u, 1) & 1u, 1);
                if (!flags.zf) {
                    did_snap = true;
                    gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                    flags.minus(this->read(0x173530u, logic::globals::kInputChannelCountsBase + gp[esi], 2), gp[ecx] & 0xffffu, 2);
                    if (!flags.zf && (flags.sf == flags.of)) {
                        for (;;) {
                            gp[ebx] = this->read(0x173540u, gp[esp] + 0x10u, 4);
                            gp[eax] = sign_ext16(gp[ecx]);
                            gp[eax] = flags.shift(gp[eax], 2u, 4);
                            gp[ebx] = this->read(0x17354au, gp[eax] + gp[ebx], 4);
                            gp[ecx] = flags.increment(gp[ecx], 4, false);
                            this->store(0x17354eu, gp[eax] + gp[edx], 4, gp[ebx]);
                            flags.minus(gp[ecx] & 0xffffu, this->read(0x173551u, logic::globals::kInputChannelCountsBase + gp[esi], 2), 2);
                            if (flags.sf == flags.of) break;
                        }
                    }
                }
            }

            if (!did_snap) {
                any_splined = true;
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                flags.scalar_compare(xmm[0], xmm[1], false);
                if (!flags.cf && !flags.zf) {
                    flags.minus(this->read(0x17356au, logic::globals::kDeltaChannelCountsBase + gp[esi], 2), gp[ecx] & 0xffffu, 2);
                    xmm[1] = xmm[0];
                    xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                    xmm[2] = xmm[1];
                    xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                    xmm[3] = xmm[2];
                    xmm[3] = _mm_mul_ss(xmm[3], xmm[0]);
                    xmm[4] = xmm[3];
                    xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
                    if (!flags.zf && (flags.sf == flags.of)) {
                        for (;;) {
                            gp[ebx] = this->read(0x173593u, gp[esp] + 0x14u, 4);
                            gp[eax] = sign_ext16(gp[ecx]);
                            gp[eax] = flags.shift(gp[eax], 2u, 4);
                            xmm[5] = _mm_set_ss(as_f32(this->read(0x17359du, gp[eax] + gp[ebx], 4)));
                            gp[ebx] = this->read(0x1735a2u, gp[esp] + 0x18u, 4);
                            xmm[6] = _mm_set_ss(as_f32(this->read(0x1735a6u, gp[eax] + gp[ebx], 4)));
                            gp[ebx] = this->read(0x1735abu, gp[esp] + 0x1cu, 4);
                            xmm[6] = _mm_mul_ss(xmm[6], xmm[3]);
                            xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
                            xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                            xmm[6] = _mm_set_ss(as_f32(this->read(0x1735bbu, gp[eax] + gp[ebx], 4)));
                            gp[ebx] = this->read(0x1735c0u, gp[esp] + 0x20u, 4);
                            xmm[6] = _mm_mul_ss(xmm[6], xmm[2]);
                            xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                            xmm[6] = _mm_set_ss(as_f32(this->read(0x1735ccu, gp[eax] + gp[ebx], 4)));
                            gp[ebx] = this->read(0x1735d1u, gp[esp] + 0x24u, 4);
                            xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
                            xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                            xmm[6] = _mm_set_ss(as_f32(this->read(0x1735ddu, gp[eax] + gp[ebx], 4)));
                            gp[ebx] = this->read(0x1735e2u, gp[esp] + 0x28u, 4);
                            xmm[6] = _mm_mul_ss(xmm[6], xmm[0]);
                            xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
                            xmm[5] = _mm_add_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x1735eeu, gp[eax] + gp[ebx], 4))));
                            gp[ecx] = flags.increment(gp[ecx], 4, false);
                            this->store(0x1735f4u, gp[eax] + gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                            flags.minus(gp[ecx] & 0xffffu, this->read(0x1735f9u, logic::globals::kDeltaChannelCountsBase + gp[esi], 2), 2);
                            if (flags.sf == flags.of) break;
                        }
                    }
                } else {
                    flags.minus(this->read(0x173604u, logic::globals::kDeltaChannelCountsBase + gp[esi], 2), 0u, 2);
                    if (!flags.zf && (flags.sf == flags.of)) {
                        for (;;) {
                            gp[eax] = sign_ext16(gp[ecx]);
                            gp[eax] = flags.shift(gp[eax], 2u, 4);
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x173616u, gp[eax] + gp[ebx], 4)));
                            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x17361bu, logic::globals::kCameraDtFloat, 4))));
                            xmm[2] = xmm[1];
                            xmm[2] = _mm_sub_ss(xmm[2], xmm[0]);
                            gp[ecx] = flags.increment(gp[ecx], 4, false);
                            this->store(0x17362bu, gp[eax] + gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                            flags.minus(gp[ecx] & 0xffffu, this->read(0x173630u, logic::globals::kDeltaChannelCountsBase + gp[esi], 2), 2);
                            if (flags.sf == flags.of) break;
                        }
                    }
                }

                flags.minus(this->read(0x173639u, gp[esp] + 0x30u, 2), logic::layout::kOrientationChannelIndex, 2);
                if (flags.sf != flags.of) {
                    gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                    flags.minus(this->read(0x173643u, logic::globals::kDeltaChannelCountsBase + gp[esi], 2), gp[ecx] & 0xffffu, 2);
                    if (!flags.zf && (flags.sf == flags.of)) {
                        for (;;) {
                            gp[eax] = sign_ext16(gp[ecx]);
                            gp[eax] = flags.shift(gp[eax], 2u, 4);
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x173656u, gp[eax] + gp[ebp], 4)));
                            xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x17365bu, gp[eax] + gp[edx], 4))));
                            gp[ecx] = flags.increment(gp[ecx], 4, false);
                            this->store(0x173661u, gp[eax] + gp[edx], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                            flags.minus(gp[ecx] & 0xffffu, this->read(0x173666u, logic::globals::kDeltaChannelCountsBase + gp[esi], 2), 2);
                            if (flags.sf == flags.of) break;
                        }
                    }
                } else {
                    gp[ecx] = gp[edx] + 0xcu;
                    gp[eax] = gp[ebp];
                    this->call(0x173676u, 0x17367bu, logic::kRotateBasisTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kRotateBasisTarget, 0x173676u); });
                }
            }

            gp[eax] = sign_ext16(this->read(0x17367bu, logic::globals::kInputChannelCountsBase + gp[esi], 2));
            gp[ecx] = this->read(0x173682u, gp[esp] + 0x10u, 4);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            this->store(0x17368bu, gp[esp] + 0x10u, 4, gp[ecx]);
            gp[ecx] = this->read(0x17368fu, gp[esp] + 0x14u, 4);
            gp[edx] = flags.plus(gp[edx], gp[eax], 4);
            gp[eax] = sign_ext16(this->read(0x173695u, logic::globals::kDeltaChannelCountsBase + gp[esi], 2));
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            gp[ebx] = this->read(0x1736a1u, gp[esp] + 0x34u, 4);
            this->store(0x1736a5u, gp[esp] + 0x14u, 4, gp[ecx]);
            this->store(0x1736a9u, gp[esp] + 0x18u, 4, flags.plus(this->read(0x1736a9u, gp[esp] + 0x18u, 4), gp[eax], 4));
            this->store(0x1736adu, gp[esp] + 0x1cu, 4, flags.plus(this->read(0x1736adu, gp[esp] + 0x1cu, 4), gp[eax], 4));
            this->store(0x1736b1u, gp[esp] + 0x20u, 4, flags.plus(this->read(0x1736b1u, gp[esp] + 0x20u, 4), gp[eax], 4));
            gp[ecx] = this->read(0x1736b5u, gp[esp] + 0x24u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            gp[ebx] = flags.plus(gp[ebx], gp[eax], 4);
            gp[ebp] = flags.plus(gp[ebp], gp[eax], 4);
            this->store(0x1736bfu, gp[esp] + 0x24u, 4, gp[ecx]);
            gp[ecx] = this->read(0x1736c3u, gp[esp] + 0x28u, 4);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            this->store(0x1736c9u, gp[esp] + 0x2cu, 4, flags.plus(this->read(0x1736c9u, gp[esp] + 0x2cu, 4), 4u, 4));
            gp[eax] = this->read(0x1736ceu, gp[esp] + 0x30u, 4);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[esi] = flags.plus(gp[esi], 2u, 4);
            flags.minus(gp[eax] & 0xffffu, logic::layout::kChannelCount, 2);
            this->store(0x1736dau, gp[esp] + 0x34u, 4, gp[ebx]);
            this->store(0x1736deu, gp[esp] + 0x28u, 4, gp[ecx]);
            this->store(0x1736e2u, gp[esp] + 0x30u, 4, gp[eax]);
            if (flags.sf == flags.of) break;
        }

        xmm[2] = _mm_set_ss(as_f32(this->read(0x1736ecu, gp[edi] + 0x138u, 4)));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1736f4u, gp[edi] + 0x13cu, 4)));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1736fcu, gp[edi] + 0x134u, 4)));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x173704u, logic::globals::kFloatOne, 4)));
        xmm[3] = xmm[2];
        xmm[3] = _mm_mul_ss(xmm[3], xmm[2]);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[0]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[3]);
        xmm[2] = xmm[1];
        xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
        xmm[0] = _mm_sub_ss(xmm[0], xmm[4]);
        this->store(0x17372au, gp[esp] + 0x34u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ecx] = this->read(0x173730u, gp[esp] + 0x34u, 4);
        gp[ecx] = flags.logic(gp[ecx] & logic::layout::kFloatExponentMask, 4);
        flags.minus(gp[ecx], logic::layout::kFloatExponentMask, 4);
        this->store(0x173740u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

        bool needs_reortho = flags.zf;
        if (!needs_reortho) {
            fp.push(static_cast<long double>(as_f32(this->read(0x17374cu, gp[esp] + 0x30u, 4))));
            fp.status &= ~0x200u;
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x173752u, logic::globals::kOrthoTolerance, 4))));
            fp.status &= ~0x200u;
            fcomip_pop(fp.st(1));
            fp.status &= ~0x200u;
            fp.pop();
            needs_reortho = (flags.cf || flags.zf);
        }

        if (!needs_reortho) {
            xmm[2] = _mm_set_ss(as_f32(this->read(0x173762u, gp[edi] + 0x144u, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x17376au, gp[edi] + 0x148u, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173772u, gp[edi] + 0x140u, 4)));
            xmm[3] = xmm[2];
            xmm[3] = _mm_mul_ss(xmm[3], xmm[2]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[0]);
            xmm[0] = _mm_add_ss(xmm[0], xmm[3]);
            xmm[2] = xmm[1];
            xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
            xmm[0] = _mm_sub_ss(xmm[0], xmm[4]);
            this->store(0x173798u, gp[esp] + 0x34u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[edx] = this->read(0x17379eu, gp[esp] + 0x34u, 4);
            gp[edx] = flags.logic(gp[edx] & logic::layout::kFloatExponentMask, 4);
            flags.minus(gp[edx], logic::layout::kFloatExponentMask, 4);
            this->store(0x1737aeu, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            needs_reortho = flags.zf;
            if (!needs_reortho) {
                fp.push(static_cast<long double>(as_f32(this->read(0x1737bau, gp[esp] + 0x30u, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = std::fabs(fp.st(0));
                fp.status &= ~0x200u;
                fp.push(static_cast<long double>(as_f32(this->read(0x1737c0u, logic::globals::kOrthoTolerance, 4))));
                fp.status &= ~0x200u;
                fcomip_pop(fp.st(1));
                fp.status &= ~0x200u;
                fp.pop();
                needs_reortho = (flags.cf || flags.zf);
            }
        }

        if (!needs_reortho) {
            xmm[0] = xmm[1];
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1737cfu, gp[edi] + 0x13cu, 4))));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1737d7u, gp[edi] + 0x134u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1737dfu, gp[edi] + 0x140u, 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1737ebu, gp[edi] + 0x144u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1737f3u, gp[edi] + 0x138u, 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            this->store(0x1737ffu, gp[esp] + 0x34u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[eax] = this->read(0x173805u, gp[esp] + 0x34u, 4);
            gp[eax] = flags.logic(gp[eax] & logic::layout::kFloatExponentMask, 4);
            flags.minus(gp[eax], logic::layout::kFloatExponentMask, 4);
            this->store(0x173813u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            needs_reortho = flags.zf;
            if (!needs_reortho) {
                fp.push(static_cast<long double>(as_f32(this->read(0x17381bu, gp[esp] + 0x30u, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = std::fabs(fp.st(0));
                fp.status &= ~0x200u;
                fp.push(static_cast<long double>(as_f32(this->read(0x173821u, logic::globals::kOrthoTolerance, 4))));
                fp.status &= ~0x200u;
                fcomip_pop(fp.st(1));
                fp.status &= ~0x200u;
                fp.pop();
                needs_reortho = (flags.cf || flags.zf);
            }
        }

        if (needs_reortho) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173831u, gp[edi] + 0x144u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173839u, gp[edi] + 0x13cu, 4))));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x173841u, gp[edi] + 0x148u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173849u, gp[edi] + 0x138u, 4))));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x173851u, gp[edi] + 0x13cu, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173859u, gp[edi] + 0x140u, 4))));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x173861u, gp[edi] + 0x144u, 4)));
            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x173869u, gp[edi] + 0x134u, 4))));
            xmm[5] = _mm_set_ss(as_f32(this->read(0x173871u, gp[edi] + 0x138u, 4)));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x17387du, gp[edi] + 0x148u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173885u, gp[edi] + 0x134u, 4))));
            xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x173891u, gp[edi] + 0x138u, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173899u, gp[edi] + 0x140u, 4))));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1738a5u, gp[edi] + 0x13cu, 4))));
            xmm[2] = _mm_sub_ss(xmm[2], xmm[3]);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x1738b1u, gp[edi] + 0x134u, 4)));
            xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1738bdu, gp[edi] + 0x13cu, 4))));
            xmm[3] = _mm_sub_ss(xmm[3], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1738c9u, gp[edi] + 0x134u, 4)));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
            xmm[0] = _mm_sub_ss(xmm[0], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1738d9u, gp[edi] + 0x138u, 4)));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
            this->store(0x1738e5u, gp[edi] + 0x144u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x1738edu, gp[edi] + 0x148u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            xmm[5] = _mm_sub_ss(xmm[5], xmm[1]);
            this->store(0x1738f9u, gp[edi] + 0x140u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

            fp.push(static_cast<long double>(as_f32(this->read(0x173901u, gp[edi] + 0x13cu, 4))));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x173907u, gp[edi] + 0x138u, 4))));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x17390du, gp[edi] + 0x134u, 4))));
            fp.status &= ~0x200u;
            fp_push(0x173913u, fp.st(0));
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
            fp_push(0x173917u, fp.st(2));
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(3));
            fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
            fp.pop();
            fp_push(0x17391du, fp.st(3));
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(4));
            fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
            fp.pop();
            fp.st(0) = native_tu15_x87::root(fp.st(0));
            fp.st(3) = fp.st(0);
            fp.status &= ~0x200u;
            fp.pop();
            fp.status &= ~0x200u;
            fp.pop();
            fp.status &= ~0x200u;
            fp.pop();
            this->store(0x17392bu, gp[esp] + 0x34u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x173931u, logic::globals::kNormEpsilon, 4))));
            fp.status &= ~0x200u;
            fcomip_pop(fp.st(1));
            fp.status &= ~0x200u;
            fp.pop();
            if (flags.cf || flags.zf) {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x17393du, gp[edi] + 0x134u, 4)));
                xmm[0] = xmm[4];
                xmm[0] = _mm_div_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173948u, gp[esp] + 0x34u, 4))));
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                this->store(0x173952u, gp[edi] + 0x134u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x17395au, gp[edi] + 0x138u, 4)));
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173966u, gp[edi] + 0x13cu, 4))));
                this->store(0x17396eu, gp[edi] + 0x138u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                this->store(0x173976u, gp[edi] + 0x13cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            }

            fp.push(static_cast<long double>(as_f32(this->read(0x17397eu, gp[edi] + 0x148u, 4))));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x173984u, gp[edi] + 0x144u, 4))));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x17398au, gp[edi] + 0x140u, 4))));
            fp.status &= ~0x200u;
            fp_push(0x173990u, fp.st(0));
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
            fp_push(0x173994u, fp.st(2));
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(3));
            fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
            fp.pop();
            fp_push(0x17399au, fp.st(3));
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(4));
            fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
            fp.pop();
            fp.st(0) = native_tu15_x87::root(fp.st(0));
            fp.st(3) = fp.st(0);
            fp.status &= ~0x200u;
            fp.pop();
            fp.status &= ~0x200u;
            fp.pop();
            fp.status &= ~0x200u;
            fp.pop();
            this->store(0x1739a8u, gp[esp] + 0x34u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(as_f32(this->read(0x1739aeu, logic::globals::kNormEpsilon, 4))));
            fp.status &= ~0x200u;
            fcomip_pop(fp.st(1));
            fp.status &= ~0x200u;
            fp.pop();
            if (flags.cf || flags.zf) {
                xmm[4] = _mm_div_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x1739bau, gp[esp] + 0x34u, 4))));
                xmm[0] = xmm[4];
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1739c3u, gp[edi] + 0x140u, 4))));
                this->store(0x1739cbu, gp[edi] + 0x140u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1739d3u, gp[edi] + 0x144u, 4)));
                xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
                this->store(0x1739dfu, gp[edi] + 0x144u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1739e7u, gp[edi] + 0x148u, 4)));
                xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
                this->store(0x1739f3u, gp[edi] + 0x148u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            }
        }

        gp[edi] = this->pop(0x1739fbu);
        gp[esi] = this->pop(0x1739fcu);
        gp[ebp] = this->pop(0x1739fdu);
        gp[ebx] = this->pop(0x1739feu);
        gp[esp] = flags.plus(gp[esp], 0x5cu, 4);
        this->ret(0x173a02u, 0u);
        this->publish(0x173a02u);

        if (needs_reortho) return Outcome::reorthogonalized;
        if (any_splined) return Outcome::splined_and_orthonormal;
        return Outcome::snapped_and_orthonormal;
    }

    void run() { this->reached(unsigned(integrate_camera_quintic_splines())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x173490u, 0x173a02u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_integrate_camera_quintic_splines_detail
