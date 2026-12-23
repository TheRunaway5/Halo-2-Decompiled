#pragma once
// Boundary adapter for campaign scripted camera mode evaluator (16F6A0).
// ABI: stdcall(uint32 arg0, uint32 arg1, camera_target *out_target), RET 12.
#include "campaign/native_tu15_campaign_camera_evaluate_scripted_camera_mode_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_evaluate_scripted_camera_mode_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_evaluate_scripted_camera_mode;
using Outcome = logic::campaign_camera_evaluate_scripted_camera_mode::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_EVALUATE_SCRIPTED_CAMERA_MODE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_SCRIPTED_CAMERA_MODE");
    return v;
}
enum Branch : unsigned {
    mode_unknown,
    mode_point_world,
    mode_point_attached,
    mode_spline_interpolated,
    mode_animated_evaluated,
    mode_object_evaluated,
    branch_count,
};
static_assert(unsigned(Outcome::mode_object_evaluated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera evaluate scripted camera mode"}; return v; }

template<class State, class Dispatch, class BranchFn>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    BranchFn &branch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, BranchFn &b)
        : Port<State>(s, c, t, {}), dispatch_fn(d), branch_fn(b) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::int32_t as_i32(std::uint32_t v) { return std::bit_cast<std::int32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    Outcome finish_fov_and_return(Outcome outcome, bool reload_cam, bool zero_xmm0) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        if (reload_cam) gp[esi] = this->read(0x16fc8cu, logic::globals::kScriptedCameraGlobalsPtr, 4);
        if (zero_xmm0) xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);

        gp[eax] = this->read(0x16fc95u, logic::globals::kCinematicGlobalsPtr, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x16fc9cu, logic::globals::kDefaultFovRadians, 4)));
        this->store(0x16fca4u, gp[esi] + 0x1u, 1, 0u);
        if (!flags.zf) {
            set_low_byte(gp[ecx], this->read(0x16fcaau, gp[eax] + 0x5u, 1));
            flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
            if (!flags.zf) {
                xmm[2] = _mm_set_ss(as_f32(this->read(0x16fcb1u, gp[esi] + 0x10u, 4)));
                flags.scalar_compare(xmm[2], xmm[0], true);
                set_high_byte(gp[eax], flags.bits() | 2u);
                flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
                if (flags.pf) {
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x16fcbfu, gp[esi] + 0x4u, 4)));
                    flags.scalar_compare(xmm[1], _mm_set_ss(as_f32(this->read(0x16fcc4u, gp[esi] + 0x8u, 4))), false);
                    if (!flags.cf) {
                        xmm[1] = xmm[2];
                    } else {
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x16fccfu, gp[esi] + 0x4u, 4)));
                        xmm[2] = _mm_div_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16fcd4u, gp[esi] + 0x8u, 4))));
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[2] = xmm[0];
                        } else {
                            xmm[1] = _mm_set_ss(as_f32(this->read(0x16fce3u, logic::globals::kFloatOne, 4)));
                            flags.scalar_compare(xmm[2], xmm[1], false);
                            if (!flags.cf && !flags.zf) xmm[2] = xmm[1];
                        }
                        xmm[3] = _mm_set_ss(as_f32(this->read(0x16fcf3u, gp[esi] + 0xcu, 4)));
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x16fcf8u, gp[esi] + 0x10u, 4)));
                        xmm[1] = _mm_sub_ss(xmm[1], xmm[3]);
                        xmm[1] = _mm_mul_ss(xmm[1], xmm[2]);
                        xmm[1] = _mm_add_ss(xmm[1], xmm[3]);
                    }
                }
            }
        }

        gp[eax] = gp[ebp];
        this->store(0x16fd0bu, gp[ebp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x16fd10u, gp[ebp] + 0x90u, 1, 3u);
        this->store(0x16fd17u, gp[ebp] + 0xa4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x16fd1fu, 0x16fd24u, logic::kFinalizeCameraTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kFinalizeCameraTarget, 0x16fd1fu); });

        gp[edi] = this->pop(0x16fd24u);
        gp[esi] = this->pop(0x16fd25u);
        gp[ebp] = this->pop(0x16fd26u);
        gp[ebx] = this->pop(0x16fd27u);
        gp[esp] = flags.plus(gp[esp], 0x48u, 4);
        this->ret(0x16fd2bu, 12u);
        this->publish(0x16fd2bu);
        return outcome;
    }

    Outcome evaluate_scripted_camera_mode() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x48u, 4);
        this->push(0x16f6a3u, gp[ebx]);
        gp[ebx] = this->read(0x16f6a4u, logic::globals::kGameTimeGlobalsPtr, 4);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x16f6aau, gp[ebx] + 0xcu, 4)));
        this->push(0x16f6afu, gp[ebp]);
        gp[ebp] = this->read(0x16f6b0u, gp[esp] + 0x5cu, 4);
        this->store(0x16f6b4u, gp[ebp], 4, 8u);
        flags.minus(this->read(0x16f6bbu, gp[ebx] + 0x0u, 1), 0u, 1);
        this->push(0x16f6beu, gp[esi]);
        this->push(0x16f6bfu, gp[edi]);
        bool paused = false;
        if (!flags.zf) {
            set_low_byte(gp[eax], this->read(0x16f6c2u, gp[ebx] + 0x1u, 1));
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) paused = true;
        }
        if (paused) {
            this->store(0x16f6c9u, gp[ebp], 4, 0x28u);
        } else {
            this->store(0x16f6d2u, gp[ebp], 4, 8u);
        }

        gp[esi] = this->read(0x16f6d9u, logic::globals::kScriptedCameraGlobalsPtr, 4);
        gp[eax] = sign_ext16(this->read(0x16f6dfu, gp[esi] + 0x2u, 2));
        gp[eax] = flags.increment(gp[eax], 4, true);
        flags.minus(gp[eax], 3u, 4);
        if (!flags.cf && !flags.zf) {
            return finish_fov_and_return(Outcome::mode_unknown, false, true);
        }

        const std::uint32_t raw_target = this->read(0x16f6edu, logic::globals::kModeJumpTable + gp[eax] * 4u, 4);
        switch (branch_fn(raw_target, this->s.image)) {
        case logic::layout::kCasePoint: {
            gp[edi] = this->read(0x16f6f4u, gp[esi] + 0x3cu, 4);
            flags.minus(gp[edi], logic::layout::kInvalidHandle, 4);
            bool attached = false;
            if (flags.zf) {
                xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            } else {
                this->push(0x16f700u, logic::layout::kInvalidHandle);
                gp[eax] = gp[edi];
                this->call(0x16f704u, 0x16f709u, logic::kObjectTryAndGetTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kObjectTryAndGetTarget, 0x16f704u); });
                flags.logic(gp[eax] & gp[eax], 4);
                if (flags.zf) {
                    return finish_fov_and_return(Outcome::mode_point_attached, false, true);
                }
                attached = true;
                gp[eax] = gp[ebp] + 0x50u;
                gp[ecx] = gp[edi];
                this->call(0x16f716u, 0x16f71bu, logic::kCopyObjectCameraBlockTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kCopyObjectCameraBlockTarget, 0x16f716u); });
                gp[eax] = sign_ext16(this->read(0x16f71bu, gp[esi] + 0x42u, 2));
                gp[eax] = flags.increment(gp[eax], 4, true);
                if (flags.zf) {
                    gp[edx] = this->read(0x16f86au, logic::globals::kDefaultForwardPtr, 4);
                    gp[eax] = this->read(0x16f870u, gp[edx] + 0x0u, 4);
                    gp[ecx] = gp[ebp] + 0x54u;
                    this->store(0x16f875u, gp[ecx] + 0x0u, 4, gp[eax]);
                    gp[eax] = this->read(0x16f877u, gp[edx] + 0x4u, 4);
                    this->store(0x16f87au, gp[ecx] + 0x4u, 4, gp[eax]);
                    gp[edx] = this->read(0x16f87du, gp[edx] + 0x8u, 4);
                    this->store(0x16f880u, gp[ecx] + 0x8u, 4, gp[edx]);
                    gp[ecx] = this->read(0x16f883u, logic::globals::kDefaultUpPtr, 4);
                    gp[edx] = this->read(0x16f889u, gp[ecx] + 0x0u, 4);
                    gp[eax] = gp[ebp] + 0x6cu;
                    this->store(0x16f88eu, gp[eax] + 0x0u, 4, gp[edx]);
                    gp[edx] = this->read(0x16f890u, gp[ecx] + 0x4u, 4);
                    this->store(0x16f893u, gp[eax] + 0x4u, 4, gp[edx]);
                    gp[ecx] = this->read(0x16f896u, gp[ecx] + 0x8u, 4);
                    this->store(0x16f899u, gp[eax] + 0x8u, 4, gp[ecx]);
                    gp[eax] = this->read(0x16f89cu, logic::globals::kDefaultLeftPtr, 4);
                    gp[ecx] = this->read(0x16f8a1u, gp[eax] + 0x0u, 4);
                    gp[edx] = gp[ebp] + 0x60u;
                    this->store(0x16f8a6u, gp[edx] + 0x0u, 4, gp[ecx]);
                    gp[ecx] = this->read(0x16f8a8u, gp[eax] + 0x4u, 4);
                    this->store(0x16f8abu, gp[edx] + 0x4u, 4, gp[ecx]);
                    gp[eax] = this->read(0x16f8aeu, gp[eax] + 0x8u, 4);
                    this->store(0x16f8b1u, gp[edx] + 0x8u, 4, gp[eax]);
                    gp[eax] = this->read(0x16f8b4u, gp[ebp], 4);
                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                    gp[eax] = flags.logic(gp[eax] | 0x40u, 4);
                    this->store(0x16f8bdu, gp[ebp], 4, gp[eax]);
                } else {
                    gp[eax] = flags.increment(gp[eax], 4, true);
                    if (!flags.zf) {
                        gp[eax] = this->read(0x16f8b4u, gp[ebp], 4);
                        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                        gp[eax] = flags.logic(gp[eax] | 0x40u, 4);
                        this->store(0x16f8bdu, gp[ebp], 4, gp[eax]);
                    } else {
                        gp[ecx] = this->read(0x16f72du, logic::globals::kDefaultForwardPtr, 4);
                        gp[edx] = this->read(0x16f733u, gp[ecx] + 0x0u, 4);
                        gp[eax] = gp[ebp] + 0x54u;
                        this->store(0x16f738u, gp[eax] + 0x0u, 4, gp[edx]);
                        gp[edx] = this->read(0x16f73au, gp[ecx] + 0x4u, 4);
                        this->store(0x16f73du, gp[eax] + 0x4u, 4, gp[edx]);
                        gp[ecx] = this->read(0x16f740u, gp[ecx] + 0x8u, 4);
                        this->store(0x16f743u, gp[eax] + 0x8u, 4, gp[ecx]);
                        gp[eax] = this->read(0x16f746u, logic::globals::kDefaultUpPtr, 4);
                        gp[ecx] = this->read(0x16f74bu, gp[eax] + 0x0u, 4);
                        gp[edx] = gp[ebp] + 0x6cu;
                        this->store(0x16f750u, gp[edx] + 0x0u, 4, gp[ecx]);
                        gp[ecx] = this->read(0x16f752u, gp[eax] + 0x4u, 4);
                        this->store(0x16f755u, gp[edx] + 0x4u, 4, gp[ecx]);
                        gp[eax] = this->read(0x16f758u, gp[eax] + 0x8u, 4);
                        this->store(0x16f75bu, gp[edx] + 0x8u, 4, gp[eax]);
                        gp[edx] = this->read(0x16f75eu, logic::globals::kDefaultLeftPtr, 4);
                        gp[eax] = this->read(0x16f764u, gp[edx] + 0x0u, 4);
                        gp[ecx] = gp[ebp] + 0x60u;
                        this->store(0x16f769u, gp[ecx] + 0x0u, 4, gp[eax]);
                        gp[eax] = this->read(0x16f76bu, gp[edx] + 0x4u, 4);
                        this->store(0x16f76eu, gp[ecx] + 0x4u, 4, gp[eax]);
                        gp[edx] = this->read(0x16f771u, gp[edx] + 0x8u, 4);
                        this->store(0x16f774u, gp[ecx] + 0x8u, 4, gp[edx]);
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x16f777u, gp[ebp] + 0x7cu, 4)));
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f77cu, gp[ebp] + 0x80u, 4)));
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x16f784u, gp[esi] + 0x54u, 4)));
                        gp[ecx] = gp[esi] + 0x50u;
                        gp[eax] = gp[ecx];
                        gp[edx] = this->read(0x16f78eu, gp[eax] + 0x0u, 4);
                        this->store(0x16f790u, gp[esp] + 0x14u, 4, gp[edx]);
                        gp[edx] = this->read(0x16f794u, gp[eax] + 0x4u, 4);
                        gp[eax] = this->read(0x16f797u, gp[eax] + 0x8u, 4);
                        xmm[3] = _mm_set_ss(as_f32(this->read(0x16f79au, gp[esp] + 0x14u, 4)));
                        this->store(0x16f7a0u, gp[esp] + 0x1cu, 4, gp[eax]);
                        xmm[5] = _mm_set_ss(as_f32(this->read(0x16f7a4u, gp[esp] + 0x1cu, 4)));
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
                        this->store(0x16f7aeu, gp[esp] + 0x18u, 4, gp[edx]);
                        xmm[4] = _mm_set_ss(as_f32(this->read(0x16f7b2u, gp[esp] + 0x18u, 4)));
                        xmm[2] = _mm_mul_ss(xmm[2], xmm[4]);
                        xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f7c0u, gp[ebp] + 0x78u, 4)));
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
                        xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f7cdu, gp[ecx] + 0x8u, 4)));
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
                        xmm[1] = _mm_mul_ss(xmm[1], xmm[4]);
                        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f7deu, gp[ecx] + 0x0u, 4)));
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
                        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                        flags.scalar_compare(xmm[1], xmm[0], true);
                        set_high_byte(gp[eax], flags.bits() | 2u);
                        flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
                        if (flags.pf) {
                            xmm[7] = _mm_set_ss(as_f32(this->read(0x16f7f6u, gp[esi] + 0x48u, 4)));
                            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x16f7fbu, gp[esi] + 0x44u, 4))));
                            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
                            xmm[4] = _mm_set_ss(as_f32(this->read(0x16f804u, gp[esi] + 0x4cu, 4)));
                            xmm[4] = _mm_mul_ss(xmm[4], xmm[5]);
                            xmm[7] = _mm_add_ss(xmm[7], xmm[4]);
                            xmm[7] = _mm_add_ss(xmm[7], xmm[3]);
                            xmm[7] = _mm_sub_ss(xmm[7], xmm[2]);
                            xmm[7] = _mm_div_ss(xmm[7], xmm[1]);
                            xmm[1] = xmm[0];
                            xmm[1] = _mm_sub_ss(xmm[1], xmm[7]);
                        } else {
                            xmm[1] = xmm[0];
                        }
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x16f829u, gp[ecx] + 0x0u, 4)));
                        xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
                        xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f831u, gp[esi] + 0x44u, 4))));
                        this->store(0x16f836u, gp[ebp] + 0x78u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x16f83bu, gp[ecx] + 0x4u, 4)));
                        xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
                        xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f844u, gp[esi] + 0x48u, 4))));
                        this->store(0x16f849u, gp[ebp] + 0x7cu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x16f84eu, gp[ecx] + 0x8u, 4)));
                        xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
                        xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f857u, gp[esi] + 0x4cu, 4))));
                        this->store(0x16f85cu, gp[ebp] + 0x80u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                        this->store(0x16f864u, gp[ebp], 4, flags.logic(this->read(0x16f864u, gp[ebp], 4) | 0x40u, 4));
                    }
                }
            }

            flags.scalar_compare(xmm[6], xmm[0], true);
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
            if (flags.pf) {
                xmm[1] = _mm_cvtsi32_ss(xmm[1], as_i32(this->read(0x16f8ceu, gp[esi] + 0x14u, 4)));
                xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x16f8d3u, gp[ebx] + 0x4u, 4))));
                xmm[1] = _mm_div_ss(xmm[1], xmm[6]);
            } else {
                xmm[1] = xmm[0];
            }
            this->store(0x16f8e1u, gp[ebp] + 0x88u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            gp[ecx] = gp[esi] + 0x24u;
            gp[edi] = this->read(0x16f8ecu, gp[ecx] + 0x0u, 4);
            gp[eax] = gp[ebp] + 0x2cu;
            gp[edx] = gp[eax];
            this->store(0x16f8f3u, gp[edx] + 0x0u, 4, gp[edi]);
            gp[edi] = this->read(0x16f8f5u, gp[ecx] + 0x4u, 4);
            this->store(0x16f8f8u, gp[edx] + 0x4u, 4, gp[edi]);
            gp[ecx] = this->read(0x16f8fbu, gp[ecx] + 0x8u, 4);
            this->store(0x16f8feu, gp[edx] + 0x8u, 4, gp[ecx]);
            gp[edx] = gp[esi] + 0x30u;
            gp[edi] = this->read(0x16f904u, gp[edx] + 0x0u, 4);
            gp[ecx] = gp[ebp] + 0x38u;
            this->store(0x16f909u, gp[ecx] + 0x0u, 4, gp[edi]);
            gp[edi] = this->read(0x16f90bu, gp[edx] + 0x4u, 4);
            this->store(0x16f90eu, gp[ecx] + 0x4u, 4, gp[edi]);
            gp[edx] = this->read(0x16f911u, gp[edx] + 0x8u, 4);
            this->store(0x16f914u, gp[ecx] + 0x8u, 4, gp[edx]);
            gp[edx] = this->read(0x16f917u, gp[esi] + 0x3cu, 4);
            gp[ecx] = flags.logic(gp[ecx] | logic::layout::kInvalidHandle, 4);
            flags.minus(gp[edx], gp[ecx], 4);
            if (flags.zf) {
                this->store(0x16f9ffu, gp[ebp] + 0x84u, 4, gp[ecx]);
            } else {
                fp.push(static_cast<long double>(as_f32(this->read(0x16f925u, gp[ebp] + 0x30u, 4))));
                fp.status &= ~0x200u;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x16f928u, gp[eax] + 0x8u, 4)));
                fp.push(static_cast<long double>(as_f32(this->read(0x16f92du, gp[eax] + 0x0u, 4))));
                fp.status &= ~0x200u;
                xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x16f92fu, gp[esi] + 0x20u, 4))));
                fp.st(1) = native_tu15_x87::fpatan(fp.st(1), fp.st(0));
                fp.pop();
                xmm[2] = _mm_set_ss(as_f32(this->read(0x16f936u, gp[eax] + 0x4u, 4)));
                xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f93bu, gp[esi] + 0x1cu, 4))));
                xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
                xmm[2] = _mm_set_ss(as_f32(this->read(0x16f944u, gp[esi] + 0x18u, 4)));
                xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f949u, gp[eax] + 0x0u, 4))));
                xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) xmm[1] = xmm[0];
                fp.push(fp.st(0));
                fp.status &= ~0x200u;
                gp[edx] = this->read(0x16f95bu, logic::globals::kZeroPointPtr, 4);
                {
                    std::uint16_t st = 0;
                    fp.st(0) = native_tu15_x87::fsin(fp.st(0), st);
                    fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
                }
                gp[edi] = this->read(0x16f963u, gp[edx] + 0x0u, 4);
                xmm[3] = _mm_set_ss(as_f32(this->read(0x16f965u, gp[eax] + 0x0u, 4)));
                xmm[4] = _mm_set_ss(as_f32(this->read(0x16f969u, gp[ebp] + 0x30u, 4)));
                xmm[5] = _mm_set_ss(as_f32(this->read(0x16f96eu, gp[ebp] + 0x34u, 4)));
                gp[ecx] = gp[ebp] + 0x4u;
                this->store(0x16f976u, gp[ecx] + 0x0u, 4, gp[edi]);
                gp[edi] = this->read(0x16f978u, gp[edx] + 0x4u, 4);
                this->store(0x16f97bu, gp[ecx] + 0x4u, 4, gp[edi]);
                gp[edx] = this->read(0x16f97eu, gp[edx] + 0x8u, 4);
                xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
                xmm[2] = xmm[0];
                xmm[2] = _mm_sub_ss(xmm[2], xmm[1]);
                this->store(0x16f98cu, gp[ebp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
                xmm[5] = _mm_mul_ss(xmm[5], xmm[1]);
                xmm[2] = xmm[0];
                xmm[2] = _mm_sub_ss(xmm[2], xmm[3]);
                xmm[3] = xmm[0];
                xmm[3] = _mm_sub_ss(xmm[3], xmm[4]);
                xmm[4] = xmm[0];
                xmm[4] = _mm_sub_ss(xmm[4], xmm[5]);
                this->store(0x16f9aeu, gp[ecx] + 0x8u, 4, gp[edx]);
                this->store(0x16f9b1u, gp[ebp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
                this->store(0x16f9b6u, gp[esp] + 0x10u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                fp.pop();
                xmm[1] = _mm_set_ss(as_f32(this->read(0x16f9bau, gp[esp] + 0x10u, 4)));
                {
                    std::uint16_t st = 0;
                    fp.st(0) = native_tu15_x87::fcos(fp.st(0), st);
                    fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
                }
                xmm[7] = xmm[1];
                xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
                xmm[1] = _mm_mul_ss(xmm[1], xmm[2]);
                this->store(0x16f9cdu, gp[esp] + 0x64u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                fp.pop();
                xmm[5] = _mm_set_ss(as_f32(this->read(0x16f9d1u, gp[esp] + 0x64u, 4)));
                xmm[6] = xmm[5];
                xmm[6] = _mm_mul_ss(xmm[6], xmm[2]);
                xmm[5] = _mm_mul_ss(xmm[5], xmm[3]);
                xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
                xmm[1] = _mm_sub_ss(xmm[1], xmm[5]);
                this->store(0x16f9eau, gp[ebp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
                this->store(0x16f9efu, gp[ebp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                gp[eax] = this->read(0x16f9f4u, gp[esi] + 0x3cu, 4);
                this->store(0x16f9f7u, gp[ebp] + 0x84u, 4, gp[eax]);
            }
            gp[ecx] = gp[esi] + 0x18u;
            gp[eax] = this->read(0x16fa08u, gp[ecx] + 0x0u, 4);
            gp[edx] = gp[ebp] + 0x4u;
            this->store(0x16fa0du, gp[edx] + 0x0u, 4, gp[eax]);
            gp[eax] = this->read(0x16fa0fu, gp[ecx] + 0x4u, 4);
            this->store(0x16fa12u, gp[edx] + 0x4u, 4, gp[eax]);
            gp[eax] = this->read(0x16fa15u, gp[ebp], 4);
            gp[ecx] = this->read(0x16fa18u, gp[ecx] + 0x8u, 4);
            gp[eax] = flags.logic(gp[eax] | 1u, 4);
            this->store(0x16fa1eu, gp[edx] + 0x8u, 4, gp[ecx]);
            this->store(0x16fa21u, gp[ebp], 4, gp[eax]);
            return finish_fov_and_return(attached ? Outcome::mode_point_attached : Outcome::mode_point_world, false, false);
        }

        case logic::layout::kCaseSpline: {
            gp[eax] = this->read(0x16fa29u, gp[esi] + 0x5cu, 4);
            gp[ecx] = this->read(0x16fa2cu, gp[ebx] + 0x8u, 4);
            gp[ecx] = flags.minus(gp[ecx], gp[eax], 4);
            gp[eax] = gp[esi] + 0x60u;
            this->call(0x16fa34u, 0x16fa39u, logic::kEvalSplineFractionTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kEvalSplineFractionTarget, 0x16fa34u); });
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            flags.scalar_compare(xmm[1], xmm[0], false);
            this->store(0x16fa3fu, gp[esp] + 0x64u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x16fa45u, gp[ebp] + 0x88u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            bool store_clamped = (!flags.cf && !flags.zf);
            if (!store_clamped) {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x16fa4fu, logic::globals::kFloatOne, 4)));
                flags.scalar_compare(xmm[0], xmm[1], false);
                store_clamped = (!flags.cf && !flags.zf);
            }
            if (store_clamped) {
                this->store(0x16fa5cu, gp[esp] + 0x64u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            }
            gp[ecx] = gp[esi] + 0x30u;
            gp[edx] = gp[esi] + 0x24u;
            gp[eax] = gp[esp] + 0x24u;
            this->call(0x16fa6cu, 0x16fa71u, logic::kBuildBasisMatrixTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kBuildBasisMatrixTarget, 0x16fa6cu); });
            gp[ebx] = gp[esp] + 0x14u;
            gp[ecx] = gp[eax];
            this->call(0x16fa77u, 0x16fa7cu, logic::kMatrixToQuatTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kMatrixToQuatTarget, 0x16fa77u); });
            gp[edx] = this->read(0x16fa7cu, gp[esp] + 0x64u, 4);
            this->push(0x16fa80u, gp[edx]);
            gp[esi] = flags.plus(gp[esi], 0x4cu, 4);
            gp[edi] = gp[ebx];
            this->call(0x16fa86u, 0x16fa8bu, logic::kSlerpQuatTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kSlerpQuatTarget, 0x16fa86u); });

            xmm[1] = _mm_set_ss(as_f32(this->read(0x16fa8bu, gp[esp] + 0x1cu, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x16fa91u, gp[esp] + 0x20u, 4)));
            xmm[2] = xmm[1];
            xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x16fa9eu, gp[esp] + 0x18u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[0]);
            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
            xmm[2] = xmm[1];
            xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x16fab3u, gp[esp] + 0x14u, 4)));
            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
            xmm[2] = xmm[1];
            xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
            flags.scalar_compare(xmm[0], xmm[1], false);
            this->store(0x16faceu, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            if (!flags.cf && !flags.zf) {
                fp.push(static_cast<long double>(as_f32(this->read(0x16fad6u, gp[esp] + 0x10u, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = native_tu15_x87::root(fp.st(0));
                fp.st(0) = physics_solver_detail::divide(static_cast<long double>(as_f32(this->read(0x16fadcu, logic::globals::kFloatOne, 4))), fp.st(0));
                fp.push(static_cast<long double>(as_f32(this->read(0x16fae2u, gp[esp] + 0x14u, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                this->store(0x16fae8u, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                fp.pop();
                fp.push(static_cast<long double>(as_f32(this->read(0x16faecu, gp[esp] + 0x18u, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                this->store(0x16faf2u, gp[esp] + 0x18u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                fp.pop();
                fp.push(static_cast<long double>(as_f32(this->read(0x16faf6u, gp[esp] + 0x1cu, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                this->store(0x16fafcu, gp[esp] + 0x1cu, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                fp.pop();
                fp.push(static_cast<long double>(as_f32(this->read(0x16fb00u, gp[esp] + 0x20u, 4))));
                fp.status &= ~0x200u;
                fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                this->store(0x16fb06u, gp[esp] + 0x20u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                fp.pop();
                fp.status &= ~0x200u;
                fp.pop();
            } else {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x16fb0eu, logic::globals::kFloatOne, 4)));
                this->store(0x16fb16u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                this->store(0x16fb1cu, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                this->store(0x16fb22u, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                this->store(0x16fb28u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            }
            gp[ecx] = gp[esp] + 0x14u;
            gp[eax] = gp[esp] + 0x28u;
            this->call(0x16fb36u, 0x16fb3bu, logic::kQuatToMatrixTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kQuatToMatrixTarget, 0x16fb36u); });

            gp[ecx] = this->read(0x16fb3bu, gp[esp] + 0x28u, 4);
            gp[edx] = this->read(0x16fb3fu, gp[esp] + 0x2cu, 4);
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x16fb46u, gp[esp] + 0x64u, 4)));
            flags.scalar_compare(xmm[1], xmm[0], false);
            gp[eax] = gp[ebp] + 0x2cu;
            this->store(0x16fb52u, gp[eax] + 0x0u, 4, gp[ecx]);
            gp[ecx] = this->read(0x16fb54u, gp[esp] + 0x30u, 4);
            this->store(0x16fb58u, gp[eax] + 0x4u, 4, gp[edx]);
            this->store(0x16fb5bu, gp[eax] + 0x8u, 4, gp[ecx]);
            gp[eax] = this->read(0x16fb5eu, gp[esp] + 0x40u, 4);
            gp[ecx] = this->read(0x16fb62u, gp[esp] + 0x44u, 4);
            gp[edx] = gp[ebp] + 0x38u;
            this->store(0x16fb69u, gp[edx] + 0x0u, 4, gp[eax]);
            gp[eax] = this->read(0x16fb6bu, gp[esp] + 0x48u, 4);
            this->store(0x16fb6fu, gp[edx] + 0x4u, 4, gp[ecx]);
            this->store(0x16fb72u, gp[edx] + 0x8u, 4, gp[eax]);
            if (flags.cf || flags.zf) {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x16fb77u, logic::globals::kFloatOne, 4)));
                flags.scalar_compare(xmm[0], xmm[1], false);
                if (flags.cf || flags.zf) xmm[1] = xmm[0];
            }
            gp[eax] = this->read(0x16fb87u, logic::globals::kScriptedCameraGlobalsPtr, 4);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x16fb8cu, gp[eax] + 0x18u, 4)));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x16fb91u, gp[eax] + 0x40u, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x16fb96u, logic::globals::kFloatOne, 4)));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
            xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
            xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[3]);
            this->store(0x16fbaeu, gp[ebp] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x16fbb3u, gp[eax] + 0x1cu, 4)));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x16fbb8u, gp[eax] + 0x44u, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
            xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[3]);
            this->store(0x16fbc9u, gp[ebp] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x16fbceu, gp[eax] + 0x20u, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x16fbd7u, gp[eax] + 0x48u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
            this->store(0x16fbe4u, gp[ebp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            this->store(0x16fbe9u, gp[ebp], 4, flags.logic(this->read(0x16fbe9u, gp[ebp], 4) | 1u, 4));
            return finish_fov_and_return(Outcome::mode_spline_interpolated, true, true);
        }

        case logic::layout::kCaseAnimated: {
            gp[ecx] = gp[esp] + 0x64u;
            this->push(0x16fbf6u, gp[ecx]);
            gp[edx] = gp[esp] + 0x28u;
            this->push(0x16fbfbu, gp[edx]);
            this->call(0x16fbfcu, 0x16fc01u, logic::kEvaluateAnimatedPoseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kEvaluateAnimatedPoseTarget, 0x16fbfcu); });
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            gp[esi] = this->read(0x16fc03u, logic::globals::kScriptedCameraGlobalsPtr, 4);
            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            if (flags.zf) {
                return finish_fov_and_return(Outcome::mode_animated_evaluated, false, false);
            }
            gp[ecx] = this->read(0x16fc12u, gp[esp] + 0x28u, 4);
            gp[edx] = this->read(0x16fc16u, gp[esp] + 0x2cu, 4);
            gp[eax] = gp[ebp] + 0x2cu;
            this->store(0x16fc1du, gp[eax] + 0x0u, 4, gp[ecx]);
            gp[ecx] = this->read(0x16fc1fu, gp[esp] + 0x30u, 4);
            this->store(0x16fc23u, gp[eax] + 0x4u, 4, gp[edx]);
            this->store(0x16fc26u, gp[eax] + 0x8u, 4, gp[ecx]);
            gp[eax] = this->read(0x16fc29u, gp[esp] + 0x40u, 4);
            gp[ecx] = this->read(0x16fc2du, gp[esp] + 0x44u, 4);
            gp[edx] = gp[ebp] + 0x38u;
            this->store(0x16fc34u, gp[edx] + 0x0u, 4, gp[eax]);
            gp[eax] = this->read(0x16fc36u, gp[esp] + 0x48u, 4);
            this->store(0x16fc3au, gp[edx] + 0x4u, 4, gp[ecx]);
            this->store(0x16fc3du, gp[edx] + 0x8u, 4, gp[eax]);
            gp[edx] = this->read(0x16fc40u, gp[esp] + 0x4cu, 4);
            gp[eax] = this->read(0x16fc44u, gp[esp] + 0x50u, 4);
            gp[ecx] = gp[ebp] + 0x4u;
            this->store(0x16fc4bu, gp[ecx] + 0x0u, 4, gp[edx]);
            gp[edx] = this->read(0x16fc4du, gp[esp] + 0x54u, 4);
            this->store(0x16fc51u, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[eax] = this->read(0x16fc54u, gp[ebp], 4);
            gp[eax] = flags.logic(gp[eax] | 0x19u, 4);
            this->store(0x16fc5au, gp[ecx] + 0x8u, 4, gp[edx]);
            this->store(0x16fc5du, gp[ebp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x16fc62u, gp[ebp] + 0x88u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x16fc6au, gp[ebp], 4, gp[eax]);
            this->store(0x16fc6du, gp[ebp] + 0x84u, 4, logic::layout::kInvalidHandle);
            return finish_fov_and_return(Outcome::mode_animated_evaluated, false, true);
        }

        case logic::layout::kCaseObject: {
            this->call(0x16fc79u, 0x16fc7eu, logic::kGetCinematicObjectTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kGetCinematicObjectTarget, 0x16fc79u); });
            gp[ecx] = gp[eax];
            flags.minus(gp[ecx], logic::layout::kInvalidHandle, 4);
            if (flags.zf) {
                return finish_fov_and_return(Outcome::mode_object_evaluated, false, true);
            }
            gp[eax] = gp[ebp];
            this->call(0x16fc87u, 0x16fc8cu, logic::kEvalObjectCameraTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kEvalObjectCameraTarget, 0x16fc87u); });
            return finish_fov_and_return(Outcome::mode_object_evaluated, true, true);
        }

        default:
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    void run() { this->reached(unsigned(evaluate_scripted_camera_mode())); }
};

template<class State, class Reference, class Dispatch, class BranchFn>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch, BranchFn &&branch_fn) {
    return run_owner(
        s, 0x16f6a0u, 0x16fd2bu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch, BranchFn>{v, c, t, dispatch, branch_fn}; });
}
} // namespace halo2::native_campaign_camera_evaluate_scripted_camera_mode_detail
