#pragma once
// Boundary adapter for campaign camera shake composition and collision clip (171A50).
// ABI: custom(eax=player_camera_index), RET 0.
#include "campaign/native_tu15_campaign_camera_apply_camera_shake_and_clip_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_apply_camera_shake_and_clip_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_apply_camera_shake_and_clip;
using Outcome = logic::campaign_camera_apply_camera_shake_and_clip::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_APPLY_CAMERA_SHAKE_AND_CLIP");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_APPLY_CAMERA_SHAKE_AND_CLIP");
    return v;
}
enum Branch : unsigned {
    invalid_player_unchanged,
    shaken_and_unclipped,
    shaken_and_clipped,
    repaired_basis_clipped,
    branch_count,
};
static_assert(unsigned(Outcome::repaired_basis_clipped) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera apply camera shake and clip"}; return v; }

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

    Outcome apply_camera_shake_and_clip() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x98u, 4);
        this->push(0x171a56u, gp[ebx]);
        this->push(0x171a57u, gp[ebp]);
        this->push(0x171a58u, gp[esi]);
        gp[esi] = this->read(0x171a59u, logic::globals::kIdentityTransformPtr, 4);
        this->push(0x171a5fu, gp[edi]);
        gp[ebx] = gp[eax];
        gp[ecx] = logic::layout::kTransformDwordCount;
        gp[edi] = gp[esp] + 0x74u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x171a6bu, gp[esi], 4);
            this->store(0x171a6bu, gp[edi], 4, x);
            const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }

        gp[esi] = gp[ebx];
        gp[esi] = flags.product(gp[esi], logic::layout::kCameraSlotStride);
        gp[esi] = flags.plus(gp[esi], logic::globals::kCameraSlotsBase, 4);
        flags.minus(gp[ebx], 0xffffffffu, 4);
        this->store(0x171a7eu, gp[esp] + 0x34u, 4, gp[esi]);
        const bool valid_player = !flags.zf;
        if (valid_player) {
            this->call(0x171a84u, 0x171a89u, logic::kGetDirectorModeTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kGetDirectorModeTarget, 0x171a84u); });
            flags.logic(gp[eax] & gp[eax], 4);
            if (flags.zf) {
                gp[edx] = this->read(0x171a8du, logic::globals::kFirstPersonCameraGlobalsPtr, 4);
                gp[eax] = gp[ebx];
                gp[eax] = flags.product(gp[eax], logic::layout::kFpSlotStride);
                gp[ecx] = this->read(0x171a9bu, gp[eax] + gp[edx] + 0x2094u, 4);
                gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                flags.minus(gp[ecx], 0xffffffffu, 4);
                if (!flags.zf) {
                    flags.logic(this->read(0x171aa9u, gp[eax], 1) & 4u, 1);
                    if (!flags.zf) {
                        gp[ecx] = gp[esp] + 0x74u;
                        this->push(0x171ab2u, gp[ecx]);
                        gp[edx] = gp[eax] + 0x2098u;
                        this->call(0x171ab9u, 0x171abeu, logic::kMultiplyMatrixTarget,
                                   [&](auto &v) { dispatch_fn(v, logic::kMultiplyMatrixTarget, 0x171ab9u); });
                    }
                }
            }

            gp[eax] = this->read(0x171abeu, logic::globals::kGameTimeGlobalsPtr, 4);
            flags.minus(this->read(0x171ac3u, gp[eax] + 0x0u, 1), 0u, 1);
            bool run_shake = true;
            if (!flags.zf) {
                set_low_byte(gp[ecx], this->read(0x171ac8u, gp[eax] + 0x1u, 1));
                flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                if (!flags.zf) run_shake = false;
            }
            if (run_shake) {
                gp[eax] = gp[ebx];
                this->call(0x171ad1u, 0x171ad6u, logic::kGetDirectorModeTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kGetDirectorModeTarget, 0x171ad1u); });
                gp[eax] = flags.minus(gp[eax], 0u, 4);
                bool mode_ok = flags.zf;
                if (!mode_ok) {
                    gp[eax] = flags.minus(gp[eax], 2u, 4);
                    mode_ok = flags.zf;
                }
                if (mode_ok) {
                    gp[edx] = gp[esp] + 0x74u;
                    this->push(0x171ae4u, gp[edx]);
                    this->push(0x171ae5u, gp[ebx]);
                    this->call(0x171ae6u, 0x171aebu, logic::kAccumulateCameraShakeTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kAccumulateCameraShakeTarget, 0x171ae6u); });
                }
            }
        }

        xmm[0] = _mm_set_ss(as_f32(this->read(0x171aebu, logic::globals::kFloatOne, 4)));
        gp[ebx] = gp[esi] + 0xd8u;
        gp[eax] = gp[ebx];
        gp[ecx] = this->read(0x171afbu, gp[eax] + 0x0u, 4);
        gp[edx] = this->read(0x171afdu, gp[eax] + 0x4u, 4);
        gp[eax] = this->read(0x171b00u, gp[eax] + 0x8u, 4);
        this->store(0x171b03u, gp[esp] + 0x1cu, 4, gp[ecx]);
        this->store(0x171b07u, gp[esp] + 0x20u, 4, gp[edx]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x171b0bu, gp[esp] + 0x20u, 4)));
        this->store(0x171b11u, gp[esp] + 0x24u, 4, gp[eax]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x171b15u, gp[esp] + 0x24u, 4)));
        gp[eax] = gp[esi] + 0xe4u;
        gp[ecx] = gp[eax];
        gp[edx] = this->read(0x171b23u, gp[ecx] + 0x0u, 4);
        this->store(0x171b25u, gp[esp] + 0x10u, 4, gp[edx]);
        gp[edx] = this->read(0x171b29u, gp[ecx] + 0x4u, 4);
        gp[ecx] = this->read(0x171b2cu, gp[ecx] + 0x8u, 4);
        this->store(0x171b2fu, gp[esp] + 0x14u, 4, gp[edx]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x171b33u, gp[esp] + 0x14u, 4)));
        this->store(0x171b39u, gp[esp] + 0x18u, 4, gp[ecx]);
        gp[edx] = gp[ebx];
        gp[ecx] = this->read(0x171b3fu, gp[edx] + 0x0u, 4);
        this->store(0x171b41u, gp[esp] + 0x44u, 4, gp[ecx]);
        gp[ecx] = this->read(0x171b45u, gp[edx] + 0x4u, 4);
        gp[edx] = this->read(0x171b48u, gp[edx] + 0x8u, 4);
        this->store(0x171b4bu, gp[esp] + 0x48u, 4, gp[ecx]);
        this->store(0x171b4fu, gp[esp] + 0x3cu, 4, gp[eax]);
        gp[ecx] = this->read(0x171b53u, gp[eax] + 0x0u, 4);
        this->store(0x171b55u, gp[esp] + 0x4cu, 4, gp[edx]);
        gp[edx] = this->read(0x171b59u, gp[eax] + 0x4u, 4);
        gp[eax] = this->read(0x171b5cu, gp[eax] + 0x8u, 4);
        this->store(0x171b5fu, gp[esp] + 0x5cu, 4, gp[ecx]);
        gp[ebp] = gp[esi] + 0xb8u;
        this->store(0x171b69u, gp[esp] + 0x40u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x171b6fu, gp[esp] + 0x18u, 4)));
        this->store(0x171b75u, gp[esp] + 0x60u, 4, gp[edx]);
        xmm[5] = xmm[0];
        xmm[5] = _mm_mul_ss(xmm[5], xmm[1]);
        gp[ecx] = gp[ebp];
        gp[edx] = this->read(0x171b82u, gp[ecx] + 0x0u, 4);
        xmm[4] = xmm[2];
        xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
        xmm[4] = _mm_sub_ss(xmm[4], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x171b8fu, gp[esp] + 0x10u, 4)));
        this->store(0x171b95u, gp[esp] + 0x64u, 4, gp[eax]);
        gp[eax] = this->read(0x171b99u, gp[ecx] + 0x4u, 4);
        gp[ecx] = this->read(0x171b9cu, gp[ecx] + 0x8u, 4);
        this->store(0x171b9fu, gp[esp] + 0x68u, 4, gp[edx]);
        this->store(0x171ba3u, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x171ba9u, gp[esp] + 0x1cu, 4)));
        gp[edx] = gp[esp] + 0x40u;
        xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
        xmm[2] = _mm_mul_ss(xmm[2], xmm[5]);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[5]);
        xmm[3] = _mm_mul_ss(xmm[3], xmm[4]);
        this->store(0x171bc3u, gp[esp] + 0x70u, 4, gp[ecx]);
        this->push(0x171bc7u, gp[edx]);
        xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
        xmm[1] = _mm_sub_ss(xmm[1], xmm[3]);
        gp[edx] = gp[esp] + 0x78u;
        gp[ecx] = gp[esp] + 0x44u;
        this->store(0x171bd8u, gp[esp] + 0x58u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x171bdeu, gp[esp] + 0x5cu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x171be4u, gp[esp] + 0x70u, 4, gp[eax]);
        this->call(0x171be8u, 0x171bedu, logic::kMultiplyMatrixTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kMultiplyMatrixTarget, 0x171be8u); });

        gp[eax] = this->read(0x171bedu, gp[esp] + 0x44u, 4);
        gp[ecx] = this->read(0x171bf1u, gp[esp] + 0x48u, 4);
        gp[edx] = this->read(0x171bf5u, gp[esp] + 0x4cu, 4);
        this->store(0x171bf9u, gp[esp] + 0x1cu, 4, gp[eax]);
        gp[eax] = this->read(0x171bfdu, gp[esp] + 0x5cu, 4);
        this->store(0x171c01u, gp[esp] + 0x20u, 4, gp[ecx]);
        gp[ecx] = this->read(0x171c05u, gp[esp] + 0x60u, 4);
        this->store(0x171c09u, gp[esp] + 0x24u, 4, gp[edx]);
        gp[edx] = this->read(0x171c0du, gp[esp] + 0x64u, 4);
        this->store(0x171c11u, gp[esp] + 0x10u, 4, gp[eax]);
        gp[eax] = this->read(0x171c15u, gp[esp] + 0x68u, 4);
        this->store(0x171c19u, gp[esp] + 0x14u, 4, gp[ecx]);
        gp[ecx] = this->read(0x171c1du, gp[esp] + 0x6cu, 4);
        this->store(0x171c21u, gp[esp] + 0x18u, 4, gp[edx]);
        this->store(0x171c25u, gp[esp] + 0x28u, 4, gp[eax]);
        this->store(0x171c29u, gp[esp] + 0x2cu, 4, gp[ecx]);
        gp[edx] = this->read(0x171c2du, gp[esp] + 0x70u, 4);
        gp[edi] = gp[esp] + 0x10u;
        gp[esi] = gp[esp] + 0x1cu;
        this->store(0x171c39u, gp[esp] + 0x30u, 4, gp[edx]);
        this->call(0x171c3du, 0x171c42u, logic::kValidateBasisTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kValidateBasisTarget, 0x171c3du); });
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        bool repaired_basis = false;
        if (flags.zf) {
            repaired_basis = true;
            gp[esi] = this->read(0x171c46u, logic::globals::kDefaultForwardPtr, 4);
            gp[ecx] = gp[esi];
            gp[eax] = gp[esp] + 0x1cu;
            this->call(0x171c52u, 0x171c57u, logic::kNormalizeVectorTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kNormalizeVectorTarget, 0x171c52u); });
            gp[ecx] = gp[esi];
            gp[eax] = gp[edi];
            this->call(0x171c5bu, 0x171c60u, logic::kNormalizeVectorTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kNormalizeVectorTarget, 0x171c5bu); });
            gp[esi] = gp[esp] + 0x1cu;
            this->call(0x171c64u, 0x171c69u, logic::kValidateBasisTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kValidateBasisTarget, 0x171c64u); });
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (flags.zf) {
                gp[eax] = this->read(0x171c6du, logic::globals::kDefaultForwardPtr, 4);
                gp[ecx] = this->read(0x171c72u, gp[eax] + 0x0u, 4);
                gp[edx] = this->read(0x171c74u, gp[eax] + 0x4u, 4);
                gp[eax] = this->read(0x171c77u, gp[eax] + 0x8u, 4);
                this->store(0x171c7au, gp[esp] + 0x1cu, 4, gp[ecx]);
                gp[ecx] = this->read(0x171c7eu, logic::globals::kDefaultUpPtr, 4);
                this->store(0x171c84u, gp[esp] + 0x20u, 4, gp[edx]);
                gp[edx] = this->read(0x171c88u, gp[ecx] + 0x0u, 4);
                this->store(0x171c8au, gp[esp] + 0x24u, 4, gp[eax]);
                gp[eax] = this->read(0x171c8eu, gp[ecx] + 0x4u, 4);
                gp[ecx] = this->read(0x171c91u, gp[ecx] + 0x8u, 4);
                this->store(0x171c94u, gp[esp] + 0x10u, 4, gp[edx]);
                this->store(0x171c98u, gp[esp] + 0x14u, 4, gp[eax]);
                this->store(0x171c9cu, gp[esp] + 0x18u, 4, gp[ecx]);
            }
        }

        gp[edx] = this->read(0x171ca0u, gp[esp] + 0x34u, 4);
        flags.logic(this->read(0x171ca4u, gp[edx] + 0x8u, 1) & 0x10u, 1);
        bool clipped = false;
        if (flags.zf) {
            gp[edx] = gp[esp] + 0x28u;
            gp[esi] = gp[esp] + 0x34u;
            this->call(0x171cb6u, 0x171cbbu, logic::kLocatePointBspTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kLocatePointBspTarget, 0x171cb6u); });
            gp[eax] = this->read(0x171cbbu, gp[esp] + 0x38u, 4);
            set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
            flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
            if (!flags.zf) {
                gp[esi] = this->read(0x171cc7u, logic::globals::kStructureBspPtr, 4);
                gp[edi] = this->read(0x171ccdu, gp[esi] + 0xa0u, 4);
                gp[eax] = sign_ext16(gp[eax]);
                gp[eax] = flags.product(gp[eax], logic::layout::kClusterStride);
                gp[eax] = flags.plus(gp[eax], gp[edi], 4);
                set_low_byte(gp[eax], this->read(0x171cdeu, gp[eax] + 0x70u, 1));
                flags.minus(gp[eax] & 0xffu, 0xffu, 1);
                if (!flags.zf) {
                    gp[esi] = this->read(0x171ce5u, gp[esi] + 0x68u, 4);
                    gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                    set_low_byte(gp[ecx], gp[eax] & 0xffu);
                    gp[ecx] = flags.logic(gp[ecx] & 0x7fu, 4);
                    gp[ecx] = gp[ecx] + gp[ecx] * 2u;
                    flags.minus(this->read(0x171cf2u, gp[esi] + gp[ecx] * 8u + 0x2u, 2), 0xffffu, 2);
                    gp[ecx] = gp[esi] + gp[ecx] * 8u;
                    if (!flags.zf) {
                        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                        bool set_flag = !flags.sf;
                        if (!set_flag) {
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x171d01u, gp[ecx] + 0x8u, 4)));
                            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x171d06u, gp[esp] + 0x2cu, 4))));
                            xmm[1] = _mm_set_ss(as_f32(this->read(0x171d0cu, gp[ecx] + 0xcu, 4)));
                            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x171d11u, gp[esp] + 0x30u, 4))));
                            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
                            xmm[1] = _mm_set_ss(as_f32(this->read(0x171d1bu, gp[ecx] + 0x4u, 4)));
                            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x171d20u, gp[esp] + 0x28u, 4))));
                            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
                            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x171d2au, gp[ecx] + 0x10u, 4))));
                            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
                            flags.scalar_compare(xmm[1], xmm[0], false);
                            set_flag = (!flags.cf && !flags.zf);
                        }
                        if (set_flag) set_low_byte(gp[edx], 1u);
                    }
                }
            }
            gp[eax] = gp[esp] + 0x34u;
            this->push(0x171d3du, gp[eax]);
            gp[esi] = gp[esp] + 0x2cu;
            gp[eax] = gp[ebp];
            this->call(0x171d44u, 0x171d49u, logic::kRaycastSegmentTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kRaycastSegmentTarget, 0x171d44u); });
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) {
                clipped = true;
                xmm[0] = _mm_set_ss(as_f32(this->read(0x171d4du, gp[esp] + 0x34u, 4)));
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x171d53u, logic::globals::kClipPullbackScale, 4))));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x171d5bu, logic::globals::kFloatOne, 4)));
                xmm[2] = _mm_set_ss(as_f32(this->read(0x171d63u, gp[esp] + 0x28u, 4)));
                xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                xmm[3] = xmm[1];
                xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x171d74u, gp[ebp] + 0x0u, 4))));
                xmm[3] = _mm_add_ss(xmm[3], xmm[2]);
                xmm[2] = _mm_set_ss(as_f32(this->read(0x171d7du, gp[esp] + 0x2cu, 4)));
                this->store(0x171d83u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x171d89u, gp[ebp] + 0x4u, 4)));
                xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
                xmm[3] = _mm_add_ss(xmm[3], xmm[2]);
                xmm[2] = _mm_set_ss(as_f32(this->read(0x171d9au, gp[ebp] + 0x8u, 4)));
                xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
                xmm[1] = _mm_set_ss(as_f32(this->read(0x171da3u, gp[esp] + 0x30u, 4)));
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
                this->store(0x171db1u, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
                this->store(0x171db7u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            }
        }

        gp[ecx] = this->read(0x171dbdu, gp[esp] + 0x28u, 4);
        gp[edx] = this->read(0x171dc1u, gp[esp] + 0x2cu, 4);
        gp[eax] = this->read(0x171dc5u, gp[esp] + 0x30u, 4);
        this->store(0x171dc9u, gp[ebp] + 0x0u, 4, gp[ecx]);
        gp[ecx] = this->read(0x171dccu, gp[esp] + 0x1cu, 4);
        this->store(0x171dd0u, gp[ebp] + 0x4u, 4, gp[edx]);
        gp[edx] = this->read(0x171dd3u, gp[esp] + 0x20u, 4);
        this->store(0x171dd7u, gp[ebx] + 0x0u, 4, gp[ecx]);
        gp[ecx] = this->read(0x171dd9u, gp[esp] + 0x10u, 4);
        this->store(0x171dddu, gp[ebp] + 0x8u, 4, gp[eax]);
        gp[eax] = this->read(0x171de0u, gp[esp] + 0x24u, 4);
        this->store(0x171de4u, gp[ebx] + 0x4u, 4, gp[edx]);
        gp[edx] = this->read(0x171de7u, gp[esp] + 0x14u, 4);
        gp[edi] = this->pop(0x171debu);
        this->store(0x171decu, gp[ebx] + 0x8u, 4, gp[eax]);
        gp[eax] = this->read(0x171defu, gp[esp] + 0x38u, 4);
        this->store(0x171df3u, gp[eax] + 0x0u, 4, gp[ecx]);
        gp[ecx] = this->read(0x171df5u, gp[esp] + 0x14u, 4);
        gp[esi] = this->pop(0x171df9u);
        gp[ebp] = this->pop(0x171dfau);
        this->store(0x171dfbu, gp[eax] + 0x4u, 4, gp[edx]);
        this->store(0x171dfeu, gp[eax] + 0x8u, 4, gp[ecx]);
        gp[ebx] = this->pop(0x171e01u);
        gp[esp] = flags.plus(gp[esp], 0x98u, 4);
        this->ret(0x171e08u, 0u);
        this->publish(0x171e08u);

        if (!valid_player) return Outcome::invalid_player_unchanged;
        if (repaired_basis && clipped) return Outcome::repaired_basis_clipped;
        if (clipped) return Outcome::shaken_and_clipped;
        return Outcome::shaken_and_unclipped;
    }

    void run() { this->reached(unsigned(apply_camera_shake_and_clip())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x171a50u, 0x171e08u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_apply_camera_shake_and_clip_detail
