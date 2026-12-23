#pragma once
// Boundary adapter for campaign camera collision distance bisection (174690).
// ABI: custom(eax=up_ptr, ecx=fwd_ptr, [esp+4]=focus_ptr, [esp+8]=in_out_dist_ptr, [esp+12]=pad), RET 12.
#include "campaign/native_tu15_campaign_camera_bisect_camera_collision_distance_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_bisect_camera_collision_distance_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_bisect_camera_collision_distance;
using Outcome = logic::campaign_camera_bisect_camera_collision_distance::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_BISECT_CAMERA_COLLISION_DISTANCE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_BISECT_CAMERA_COLLISION_DISTANCE");
    return v;
}
enum Branch : unsigned {
    no_side_hit_center_only,
    bisected_positive_blend,
    bisected_negative_blend,
    branch_count,
};
static_assert(unsigned(Outcome::bisected_negative_blend) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera bisect camera collision distance"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::int32_t as_i32(std::uint32_t v) { return std::bit_cast<std::int32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    Outcome bisect_camera_collision_distance() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0xb8u, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174696u, logic::globals::kFloatOne, 4)));
        this->push(0x17469eu, gp[ebx]);
        this->push(0x17469fu, gp[ebp]);
        gp[ebp] = this->read(0x1746a0u, gp[esp] + 0xc4u, 4);
        this->push(0x1746a7u, gp[esi]);
        this->push(0x1746a8u, gp[edi]);
        gp[edx] = gp[ebp];
        gp[esi] = gp[esp] + 0x3cu;
        gp[ebx] = gp[eax];
        gp[edi] = gp[ecx];
        this->store(0x1746b3u, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x1746b9u, 0x1746beu, logic::kLocatePointBspTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kLocatePointBspTarget, 0x1746b9u); });

        gp[eax] = this->read(0x1746beu, gp[esp] + 0x40u, 4);
        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
        this->store(0x1746c6u, gp[esp] + 0x13u, 1, 0u);
        bool clear_xmm1 = true;
        if (!flags.zf) {
            gp[esi] = this->read(0x1746cdu, logic::globals::kStructureBspPtr, 4);
            gp[edx] = this->read(0x1746d3u, gp[esi] + 0xa0u, 4);
            gp[eax] = sign_ext16(gp[eax]);
            gp[eax] = flags.product(gp[eax], logic::layout::kClusterStride);
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            set_low_byte(gp[eax], this->read(0x1746e4u, gp[eax] + 0x70u, 1));
            flags.minus(gp[eax] & 0xffu, 0xffu, 1);
            if (!flags.zf) {
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                set_low_byte(gp[ecx], gp[eax] & 0xffu);
                gp[ecx] = flags.logic(gp[ecx] & 0x7fu, 4);
                gp[edx] = gp[ecx] + gp[ecx] * 2u;
                gp[ecx] = this->read(0x1746f5u, gp[esi] + 0x68u, 4);
                flags.minus(this->read(0x1746f8u, gp[ecx] + gp[edx] * 8u + 0x2u, 2), 0xffffu, 2);
                gp[ecx] = gp[ecx] + gp[edx] * 8u;
                if (!flags.zf) {
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    if (!flags.sf) {
                        this->store(0x174741u, gp[esp] + 0x13u, 1, 1u);
                    } else {
                        clear_xmm1 = false;
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x174707u, gp[ecx] + 0xcu, 4)));
                        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x17470cu, gp[ebp] + 0x8u, 4))));
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x174711u, gp[ecx] + 0x8u, 4)));
                        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x174716u, gp[ebp] + 0x4u, 4))));
                        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x17471fu, gp[ebp] + 0x0u, 4)));
                        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x174724u, gp[ecx] + 0x4u, 4))));
                        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
                        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x17472du, gp[ecx] + 0x10u, 4))));
                        xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
                        flags.scalar_compare(xmm[1], xmm[0], false);
                        if (!flags.cf && !flags.zf) {
                            this->store(0x17473au, gp[esp] + 0x13u, 1, 1u);
                        }
                    }
                }
            }
        }
        if (clear_xmm1) {
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
        }

        gp[edx] = this->read(0x174749u, gp[esp] + 0xd0u, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174750u, gp[edx], 4)));
        xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174754u, gp[esp] + 0xd4u, 4))));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x17475du, gp[edi] + 0x4u, 4)));
        set_low_byte(gp[edx], this->read(0x174762u, gp[esp] + 0x13u, 1));
        xmm[3] = xmm[0];
        xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x174769u, gp[edi] + 0x0u, 4))));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174771u, gp[edi] + 0x8u, 4))));
        xmm[2] = xmm[1];
        xmm[2] = _mm_sub_ss(xmm[2], xmm[3]);
        xmm[3] = xmm[1];
        xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174784u, gp[ebp] + 0x0u, 4)));
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x174789u, gp[ebp] + 0x8u, 4))));
        xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
        this->store(0x174792u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174798u, gp[ebp] + 0x4u, 4)));
        gp[eax] = gp[esp] + 0x18u;
        xmm[3] = _mm_sub_ss(xmm[3], xmm[4]);
        this->push(0x1747a5u, gp[eax]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[3]);
        gp[esi] = gp[esp] + 0x34u;
        gp[eax] = gp[ebp];
        this->store(0x1747b0u, gp[esp] + 0x38u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x1747b6u, gp[esp] + 0x3cu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->call(0x1747bcu, 0x1747c1u, logic::kRaycastSegmentTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kRaycastSegmentTarget, 0x1747bcu); });

        xmm[1] = _mm_set_ss(as_f32(this->read(0x1747c1u, gp[ebx] + 0x4u, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1747c6u, gp[edi] + 0x8u, 4))));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x1747cbu, gp[edi] + 0x4u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1747d0u, gp[ebx] + 0x8u, 4))));
        xmm[3] = _mm_set_ss(as_f32(this->read(0x1747d5u, gp[ebx] + 0x0u, 4)));
        xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x1747d9u, gp[edi] + 0x8u, 4))));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1747deu, gp[esp] + 0x18u, 4)));
        gp[ecx] = this->read(0x1747e4u, gp[esp] + 0xd0u, 4);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x1747ebu, gp[ebx] + 0x4u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x1747f0u, gp[edi] + 0x0u, 4))));
        xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x1747f8u, gp[edi] + 0x0u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1747fcu, gp[ebx] + 0x8u, 4))));
        xmm[2] = _mm_sub_ss(xmm[2], xmm[3]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x174805u, gp[edi] + 0x4u, 4)));
        xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x17480au, gp[ebx] + 0x0u, 4))));
        xmm[3] = _mm_sub_ss(xmm[3], xmm[4]);
        gp[edx] = gp[ebx];
        gp[eax] = this->read(0x174814u, gp[edx] + 0x0u, 4);
        this->store(0x174816u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x17481cu, gp[ecx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174820u, logic::globals::kProbeHalfWidthScale, 4))));
        gp[ecx] = this->read(0x174828u, gp[edx] + 0x4u, 4);
        gp[edx] = this->read(0x17482bu, gp[edx] + 0x8u, 4);
        this->store(0x17482eu, gp[esp] + 0x48u, 4, gp[eax]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x174832u, gp[esp] + 0x48u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
        this->store(0x17483cu, gp[esp] + 0x48u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
        this->store(0x174842u, gp[esp] + 0x4cu, 4, gp[ecx]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x174846u, gp[esp] + 0x4cu, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
        this->store(0x174850u, gp[esp] + 0x50u, 4, gp[edx]);
        this->store(0x174854u, gp[esp] + 0x4cu, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x17485au, gp[esp] + 0x50u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
        xmm[3] = _mm_mul_ss(xmm[3], xmm[0]);
        gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
        this->store(0x174872u, gp[esp] + 0x14u, 4, 0u);
        this->store(0x17487au, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
        this->store(0x174880u, gp[esp] + 0x54u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x174886u, gp[esp] + 0x58u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        this->store(0x17488cu, gp[esp] + 0x5cu, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
        gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);

        for (;;) {
            set_low_byte(gp[ecx], this->read(0x174894u, gp[esp] + 0x13u, 1));
            set_low_byte(gp[eax], gp[ebx] & 0xffu);
            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 2u, 1));
            set_low_byte(gp[eax], flags.minus(0u, gp[eax] & 0xffu, 1));
            this->store(0x17489eu, gp[esp] + 0x90u, 2, 0xffffu);
            gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
            gp[eax] = flags.logic(gp[eax] & 2u, 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            xmm[3] = _mm_cvtsi32_ss(xmm[3], as_i32(gp[eax]));
            gp[eax] = gp[edi];
            gp[eax] = flags.logic(gp[eax] & 1u, 4);
            flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
            gp[esi] = gp[eax] + gp[eax] * 2u;
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1748bcu, gp[esp] + 0x48u + gp[esi] * 4u, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1748c2u, gp[esp] + 0x4cu + gp[esi] * 4u, 4)));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x1748c8u, gp[esp] + 0x50u + gp[esi] * 4u, 4)));
            gp[esi] = gp[esp] + 0x48u + gp[esi] * 4u;
            xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
            xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1748d6u, gp[esp] + 0x30u, 4))));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[3]);
            xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1748e0u, gp[esp] + 0x34u, 4))));
            xmm[2] = _mm_mul_ss(xmm[2], xmm[3]);
            xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1748eau, gp[esp] + 0x38u, 4))));
            this->store(0x1748f0u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            gp[eax] = logic::layout::kDefaultCollisionFlags;
            if (!flags.zf) gp[eax] = logic::layout::kFilteredCollisionFlags;
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174902u, gp[ebp] + 0x0u, 4))));
            xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x174907u, gp[ebp] + 0x4u, 4))));
            xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x17490cu, gp[ebp] + 0x8u, 4))));
            gp[ecx] = gp[esp] + 0x6cu;
            this->push(0x174915u, gp[ecx]);
            this->push(0x174916u, 0xffffffffu);
            this->push(0x174918u, 0xffffffffu);
            gp[edx] = gp[esp] + 0x48u;
            this->push(0x17491eu, gp[edx]);
            this->push(0x17491fu, gp[ebp]);
            this->push(0x174920u, gp[eax]);
            this->store(0x174921u, gp[esp] + 0x54u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x174927u, gp[esp] + 0x58u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x17492du, gp[esp] + 0x5cu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            this->call(0x174933u, 0x174938u, logic::kCollisionTestVectorTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kCollisionTestVectorTarget, 0x174933u); });
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x17493cu, gp[esp] + 0x70u, 4)));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x174942u, gp[esp] + 0x24u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    this->store(0x17494du, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x174953u, gp[esp] + 0x20u, 4)));
                    this->store(0x174959u, gp[esp] + 0x14u, 4, gp[esi]);
                    this->store(0x17495du, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                }
            }
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[edi] = flags.increment(gp[edi], 4, false);
            flags.minus(gp[ebx] & 0xffffu, logic::layout::kProbeCount, 2);
            if (flags.sf == flags.of) break;
        }

        gp[esi] = this->read(0x17496fu, gp[esp] + 0x14u, 4);
        flags.logic(gp[esi] & gp[esi], 4);
        Outcome outcome = Outcome::no_side_hit_center_only;
        if (flags.zf) {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x174b2du, gp[esp] + 0x18u, 4)));
        } else {
            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            this->store(0x17497eu, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x174984u, gp[esp] + 0x1cu, 4)));
            this->store(0x17498au, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x174990u, gp[esp] + 0x18u, 4)));
            this->store(0x174996u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x17499cu, gp[esp] + 0x24u, 4)));
            this->store(0x1749a2u, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[edi] = logic::layout::kBisectIterations;

            for (;;) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1749b0u, gp[esp] + 0x28u, 4)));
                xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1749b6u, gp[esp] + 0x2cu, 4))));
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1749bcu, logic::globals::kFloatHalf, 4))));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x1749c4u, gp[esi] + 0x0u, 4)));
                xmm[2] = _mm_set_ss(as_f32(this->read(0x1749c8u, gp[esi] + 0x4u, 4)));
                set_low_byte(gp[ecx], this->read(0x1749cdu, gp[esp] + 0x13u, 1));
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1749d5u, gp[esp] + 0x30u, 4))));
                xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1749dfu, gp[esp] + 0x34u, 4))));
                this->store(0x1749e5u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1749ebu, gp[esi] + 0x8u, 4))));
                xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1749f0u, gp[esp] + 0x38u, 4))));
                set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) ^ (gp[ebx] & 0xffu), 1));
                flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                this->store(0x1749fau, gp[esp] + 0x90u, 2, 0xffffu);
                gp[eax] = logic::layout::kDefaultCollisionFlags;
                if (!flags.zf) gp[eax] = logic::layout::kFilteredCollisionFlags;
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x174a10u, gp[ebp] + 0x0u, 4))));
                xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x174a15u, gp[ebp] + 0x4u, 4))));
                xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174a1au, gp[ebp] + 0x8u, 4))));
                gp[ecx] = gp[esp] + 0x6cu;
                this->push(0x174a23u, gp[ecx]);
                this->push(0x174a24u, 0xffffffffu);
                this->push(0x174a26u, 0xffffffffu);
                gp[edx] = gp[esp] + 0x6cu;
                this->push(0x174a2cu, gp[edx]);
                this->push(0x174a2du, gp[ebp]);
                this->push(0x174a2eu, gp[eax]);
                this->store(0x174a2fu, gp[esp] + 0x78u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                this->store(0x174a35u, gp[esp] + 0x7cu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                this->store(0x174a3bu, gp[esp] + 0x80u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                this->call(0x174a44u, 0x174a49u, logic::kCollisionTestVectorTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kCollisionTestVectorTarget, 0x174a44u); });
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                bool update_low = true;
                if (!flags.zf) {
                    fp.push(static_cast<long double>(as_f32(this->read(0x174a4du, gp[esp] + 0x70u, 4))));
                    fp.status &= ~0x200u;
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x174a51u, gp[esp] + 0x70u, 4)));
                    fp.st(0) = physics_step_detail::sub(fp.st(0), static_cast<long double>(as_f32(this->read(0x174a57u, gp[esp] + 0x1cu, 4))));
                    this->store(0x174a5bu, gp[esp] + 0x3cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    set_low_byte(gp[ebx], 1u);
                    fp.st(0) = std::fabs(fp.st(0));
                    fp.status &= ~0x200u;
                    fp.push(static_cast<long double>(as_f32(this->read(0x174a65u, logic::globals::kBisectTolerance, 4))));
                    fp.status &= ~0x200u;
                    fcomip_pop(fp.st(1));
                    fp.status &= ~0x200u;
                    fp.pop();
                    if (!flags.cf && !flags.zf) {
                        update_low = false;
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x174a71u, gp[esp] + 0x20u, 4)));
                        this->store(0x174a77u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                        this->store(0x174a7du, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    }
                }
                if (update_low) {
                    flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x174a87u, gp[esp] + 0x20u, 4)));
                    this->store(0x174a8du, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x174a93u, gp[esp] + 0x3cu, 4)));
                    if (flags.zf) {
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x174a9bu, logic::globals::kFloatOne, 4)));
                    }
                    this->store(0x174aa3u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                }
                gp[edi] = flags.increment(gp[edi], 4, true);
                if (flags.zf) break;
            }

            xmm[5] = _mm_set_ss(as_f32(this->read(0x174ab0u, gp[esp] + 0x1cu, 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x174ab6u, gp[esp] + 0x14u, 4)));
            flags.scalar_compare(xmm[5], xmm[4], false);
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x174ac2u, gp[esp] + 0x28u, 4)));
            if (!flags.cf && !flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x174acau, gp[esp] + 0x2cu, 4)));
                xmm[2] = xmm[0];
            } else {
                flags.scalar_compare(xmm[3], xmm[1], false);
                if (!flags.cf) {
                    gp[eax] = 1u;
                } else {
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                }
                xmm[0] = _mm_set_ss(as_f32(this->read(0x174ae3u, gp[esp] + 0x2cu, 4)));
                xmm[2] = _mm_cvtsi32_ss(xmm[2], as_i32(gp[eax]));
            }
            flags.scalar_compare(xmm[2], xmm[1], true);
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
            if (flags.pf) {
                outcome = Outcome::bisected_positive_blend;
                flags.scalar_compare(xmm[5], xmm[4], false);
                if (flags.cf || flags.zf) {
                    xmm[0] = xmm[3];
                }
            } else {
                outcome = Outcome::bisected_negative_blend;
                flags.scalar_compare(xmm[5], xmm[4], false);
                if (flags.cf || flags.zf) {
                    xmm[0] = xmm[3];
                }
                xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                xmm[0] = xmm[1];
            }
            xmm[1] = _mm_set_ss(as_f32(this->read(0x174b0fu, logic::globals::kFloatOne, 4)));
            xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x174b1bu, gp[esp] + 0x24u, 4))));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174b21u, gp[esp] + 0x18u, 4))));
            xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        }

        gp[eax] = this->read(0x174b33u, gp[esp] + 0xd0u, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174b3au, gp[eax], 4)));
        gp[edi] = this->pop(0x174b3eu);
        gp[esi] = this->pop(0x174b3fu);
        gp[ebp] = this->pop(0x174b40u);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        this->store(0x174b45u, gp[eax], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ebx] = this->pop(0x174b49u);
        gp[esp] = flags.plus(gp[esp], 0xb8u, 4);
        this->ret(0x174b50u, 12u);
        this->publish(0x174b50u);
        return outcome;
    }

    void run() { this->reached(unsigned(bisect_camera_collision_distance())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x174690u, 0x174b50u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_bisect_camera_collision_distance_detail
