#pragma once
// Boundary adapter for campaign animated camera pose evaluation (16FE00).
// ABI: stdcall(transform *out_xform, float *out_time) -> al=ok, RET 8.
#include "campaign/native_tu15_campaign_camera_evaluate_animated_camera_pose_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_evaluate_animated_camera_pose_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_evaluate_animated_camera_pose;
using Outcome = logic::campaign_camera_evaluate_animated_camera_pose::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_EVALUATE_ANIMATED_CAMERA_POSE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_ANIMATED_CAMERA_POSE");
    return v;
}
enum Branch : unsigned {
    animation_not_found,
    evaluated_game_time_no_flag,
    evaluated_object_anim_no_flag,
    evaluated_with_fallback_dir_and_flag,
    branch_count,
};
static_assert(unsigned(Outcome::evaluated_with_fallback_dir_and_flag) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera evaluate animated camera pose"}; return v; }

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
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff0000u) | (v & 0xffffu);
    }

    Outcome finish_destroy(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = gp[esp] + 0x94u;
        this->call(0x16ffc5u, 0x16ffcau, logic::kAnimChannelDestroyTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimChannelDestroyTarget, 0x16ffc5u); });
        gp[edi] = this->pop(0x16ffcau);
        gp[esi] = this->pop(0x16ffcbu);
        gp[ebp] = this->pop(0x16ffccu);
        set_low_byte(gp[eax], gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x16ffcfu);
        gp[esp] = flags.plus(gp[esp], 0x114u, 4);
        this->ret(0x16ffd6u, 8u);
        this->publish(0x16ffd6u);
        return outcome;
    }

    Outcome evaluate_animated_camera_pose() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x114u, 4);
        this->push(0x16fe06u, gp[ebx]);
        this->push(0x16fe07u, gp[ebp]);
        gp[ebp] = this->read(0x16fe08u, logic::globals::kScriptedCameraGlobalsPtr, 4);
        this->push(0x16fe0eu, gp[esi]);
        this->push(0x16fe0fu, gp[edi]);
        gp[eax] = gp[esp] + 0x94u;
        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) ^ (gp[ebx] & 0xffu), 1));
        gp[ebp] = flags.plus(gp[ebp], 0x40u, 4);
        this->call(0x16fe1cu, 0x16fe21u, logic::kAnimChannelInitTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimChannelInitTarget, 0x16fe1cu); });

        gp[edi] = this->read(0x16fe21u, gp[ebp] + 0x4u, 4);
        this->push(0x16fe24u, 1u);
        gp[edx] = flags.logic(gp[edx] | logic::layout::kInvalidHandle, 4);
        gp[esi] = gp[eax];
        this->call(0x16fe2bu, 0x16fe30u, logic::kAnimChannelBindTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimChannelBindTarget, 0x16fe2bu); });

        gp[esi] = this->read(0x16fe30u, gp[esp] + 0xfcu, 4);
        gp[eax] = this->read(0x16fe37u, gp[ebp] + 0x8u, 4);
        gp[edx] = this->read(0x16fe3au, logic::globals::kTagInstancesBase, 4);
        gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
        this->push(0x16fe46u, gp[eax]);
        gp[ecx] = gp[esp] + 0x14u;
        gp[esi] = flags.shift(gp[esi], 4u, 4);
        gp[edx] = this->read(0x16fe4eu, gp[esi] + gp[edx] + 0x8u, 4);
        this->push(0x16fe52u, gp[ecx]);
        this->call(0x16fe53u, 0x16fe58u, logic::kAnimGraphFindTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimGraphFindTarget, 0x16fe53u); });

        gp[edi] = flags.logic(gp[edi] | logic::layout::kInvalidHandle, 4);
        flags.minus(this->read(0x16fe5bu, gp[esp] + 0x12u, 2), gp[edi] & 0xffffu, 2);
        if (flags.zf) {
            return finish_destroy(Outcome::animation_not_found);
        }

        gp[eax] = this->read(0x16fe66u, logic::globals::kTagInstancesBase, 4);
        gp[ebx] = this->read(0x16fe6bu, gp[esp] + 0x10u, 4);
        gp[edx] = this->read(0x16fe6fu, gp[esi] + gp[eax] + 0x8u, 4);
        this->push(0x16fe73u, gp[ebx]);
        this->call(0x16fe74u, 0x16fe79u, logic::kAnimGraphGetClipTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimGraphGetClipTarget, 0x16fe74u); });

        gp[ecx] = this->read(0x16fe79u, logic::globals::kScriptedCameraGlobalsPtr, 4);
        gp[esi] = this->read(0x16fe7fu, gp[ecx] + 0x3cu, 4);
        flags.minus(gp[esi], gp[edi], 4);
        bool used_obj_anim = false;
        if (!flags.zf) {
            this->push(0x16fe86u, logic::layout::kObjectLookupTypeMask);
            gp[eax] = gp[esi];
            this->call(0x16fe8au, 0x16fe8fu, logic::kObjectTryAndGetTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kObjectTryAndGetTarget, 0x16fe8au); });
            flags.logic(gp[eax] & gp[eax], 4);
            if (!flags.zf) {
                gp[ecx] = gp[esi];
                this->call(0x16fe95u, 0x16fe9au, logic::kObjectHasValidModelTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kObjectHasValidModelTarget, 0x16fe95u); });
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                if (!flags.zf) {
                    used_obj_anim = true;
                    gp[eax] = this->read(0x16fe9eu, logic::globals::kObjectHeaderTablePtr, 4);
                    gp[ecx] = this->read(0x16fea3u, gp[eax] + 0x44u, 4);
                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                    gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
                    gp[edx] = gp[esi] + gp[esi] * 2u;
                    gp[ecx] = this->read(0x16feb2u, gp[ecx] + gp[edx] * 4u + 0x8u, 4);
                    gp[eax] = sign_ext16(this->read(0x16feb6u, gp[ecx] + 0x12au, 2));
                    gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
                    flags.minus(this->read(0x16febfu, gp[eax], 4), gp[edi], 4);
                    if (!flags.zf) {
                        flags.minus(this->read(0x16fec3u, gp[eax] + 0x6u, 2), gp[edi] & 0xffffu, 2);
                        if (!flags.zf) {
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x16fec9u, gp[eax] + 0x1cu, 4)));
                            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16feceu, logic::globals::kSecondsPerTick, 4))));
                        }
                    }
                }
            }
        }

        if (!used_obj_anim) {
            gp[eax] = this->read(0x16fed8u, logic::globals::kGameTimeGlobalsPtr, 4);
            gp[edx] = this->read(0x16feddu, gp[eax] + 0x8u, 4);
            gp[edx] = flags.minus(gp[edx], this->read(0x16fee0u, gp[ebp], 4), 4);
            xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[edx]));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16fee7u, gp[eax] + 0x4u, 4))));
        }

        gp[eax] = this->read(0x16feecu, gp[esp] + 0x12cu, 4);
        this->push(0x16fef3u, 0u);
        this->store(0x16fef5u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ecx] = this->read(0x16fefbu, gp[esp] + 0x14u, 4);
        this->push(0x16feffu, gp[ecx]);
        this->push(0x16ff00u, gp[ebx]);
        gp[edx] = gp[esp] + 0xa0u;
        this->push(0x16ff08u, gp[edx]);
        gp[ebx] = gp[esp] + 0x3cu;
        this->store(0x16ff0du, gp[eax], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x16ff11u, 0x16ff16u, logic::kAnimSampleNodeTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimSampleNodeTarget, 0x16ff11u); });

        gp[eax] = gp[esp] + 0x54u;
        this->call(0x16ff1au, 0x16ff1fu, logic::kVectorIsZeroTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kVectorIsZeroTarget, 0x16ff1au); });
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        const bool used_fallback_dir = flags.zf;
        if (used_fallback_dir) {
            gp[eax] = this->read(0x16ff23u, logic::globals::kDefaultForwardVecPtr, 4);
            gp[ecx] = this->read(0x16ff28u, gp[eax] + 0x0u, 4);
            this->store(0x16ff2au, gp[esp] + 0x54u, 4, gp[ecx]);
            gp[edx] = this->read(0x16ff2eu, gp[eax] + 0x4u, 4);
            this->store(0x16ff31u, gp[esp] + 0x58u, 4, gp[edx]);
            gp[eax] = this->read(0x16ff35u, gp[eax] + 0x8u, 4);
            this->store(0x16ff38u, gp[esp] + 0x5cu, 4, gp[eax]);
        }

        set_low_word(gp[ebp], this->read(0x16ff3cu, gp[ebp] + 0xcu, 2));
        flags.minus(gp[ebp] & 0xffffu, 0xffffu, 2);
        const bool has_flag = !flags.zf;
        if (has_flag) {
            gp[ecx] = this->read(0x16ff46u, logic::globals::kScenarioTagPtr, 4);
            gp[edx] = this->read(0x16ff4cu, gp[ecx] + logic::layout::kScenarioFlagsPtrOffset, 4);
            gp[esi] = sign_ext16(gp[ebp]);
            gp[esi] = flags.product(gp[esi], logic::layout::kScenarioFlagStride);
            fp.push(static_cast<long double>(as_f32(this->read(0x16ff58u, gp[esi] + gp[edx] + 0x34u, 4))));
            fp.status &= ~0x200u;
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fcos(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            gp[esi] = flags.plus(gp[esi], gp[edx], 4);
            gp[edx] = gp[esp] + 0x20u;
            gp[ecx] = gp[esp] + 0x14u;
            fp.push(static_cast<long double>(as_f32(this->read(0x16ff68u, gp[esi] + 0x30u, 4))));
            fp.status &= ~0x200u;
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fcos(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
            this->store(0x16ff6fu, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            fp.push(static_cast<long double>(as_f32(this->read(0x16ff73u, gp[esi] + 0x30u, 4))));
            fp.status &= ~0x200u;
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fsin(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
            this->store(0x16ff7au, gp[esp] + 0x18u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            fp.status &= ~0x200u;
            fp.pop();
            fp.push(static_cast<long double>(as_f32(this->read(0x16ff80u, gp[esi] + 0x34u, 4))));
            fp.status &= ~0x200u;
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fsin(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            this->store(0x16ff85u, gp[esp] + 0x1cu, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            this->call(0x16ff89u, 0x16ff8eu, logic::kBasisFromForwardTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kBasisFromForwardTarget, 0x16ff89u); });
            gp[eax] = gp[edx];
            gp[esi] = flags.plus(gp[esi], 0x24u, 4);
            gp[edx] = gp[esp] + 0x60u;
            this->call(0x16ff97u, 0x16ff9cu, logic::kBuildFlagTransformTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kBuildFlagTransformTarget, 0x16ff97u); });
            gp[edx] = gp[esp] + 0x2cu;
            this->push(0x16ffa0u, gp[edx]);
            gp[ecx] = gp[esp] + 0x64u;
            this->call(0x16ffa5u, 0x16ffaau, logic::kMultiplyMatrixTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kMultiplyMatrixTarget, 0x16ffa5u); });
        }

        gp[edi] = this->read(0x16ffaau, gp[esp] + 0x128u, 4);
        gp[ecx] = logic::layout::kTransformDwordCount;
        gp[esi] = gp[esp] + 0x2cu;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x16ffbau, gp[esi], 4);
            this->store(0x16ffbau, gp[edi], 4, x);
            const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
        set_low_byte(gp[ebx], 1u);

        if (used_fallback_dir && has_flag) return finish_destroy(Outcome::evaluated_with_fallback_dir_and_flag);
        if (used_obj_anim) return finish_destroy(Outcome::evaluated_object_anim_no_flag);
        return finish_destroy(Outcome::evaluated_game_time_no_flag);
    }
    void run() { this->reached(unsigned(evaluate_animated_camera_pose())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x16fe00u, 0x16ffd6u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_evaluate_animated_camera_pose_detail
