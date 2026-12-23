#pragma once
// Boundary adapter for campaign scripted camera FOV transition setup (16F5A0).
// ABI: stdcall(float fov_degrees, int16 ticks), RET 8.
#include "campaign/native_tu15_campaign_camera_set_scripted_camera_fov_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_set_scripted_camera_fov_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_set_scripted_camera_fov;
using Outcome = logic::campaign_camera_set_scripted_camera_fov::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_SET_SCRIPTED_CAMERA_FOV");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_SET_SCRIPTED_CAMERA_FOV");
    return v;
}
enum Branch : unsigned {
    fov_kept_default_start,
    fov_kept_interpolated,
    fov_kept_clamped_end,
    fov_cleared_invalid_target,
    branch_count,
};
static_assert(unsigned(Outcome::fov_cleared_invalid_target) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera set scripted camera fov"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::int32_t as_i32(std::uint32_t v) { return std::bit_cast<std::int32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    Outcome set_scripted_camera_fov() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[ecx] = this->read(0x16f5a0u, logic::globals::kScriptedCameraGlobalsPtr, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f5a6u, gp[ecx] + logic::layout::kFovStartOffset, 4)));
        xmm[3] = _mm_xor_ps(xmm[3], xmm[3]);
        flags.scalar_compare(xmm[0], xmm[3], true);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f5b1u, logic::globals::kDefaultFovRadians, 4)));
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
        if (!flags.pf) {
            this->store(0x16f5bfu, gp[ecx] + logic::layout::kFovStartOffset, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        }

        Outcome start_kind = Outcome::fov_kept_default_start;
        gp[eax] = this->read(0x16f5c4u, logic::globals::kCinematicGlobalsPtr, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        if (!flags.zf) {
            set_low_byte(gp[edx], this->read(0x16f5cdu, gp[eax] + logic::layout::kCinematicActiveByteOffset, 1));
            flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
            if (!flags.zf) {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x16f5d4u, gp[ecx] + logic::layout::kFovTargetOffset, 4)));
                flags.scalar_compare(xmm[1], xmm[3], true);
                set_high_byte(gp[eax], flags.bits() | 2u);
                flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
                if (flags.pf) {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x16f5e2u, gp[ecx] + logic::layout::kFovElapsedOffset, 4)));
                    flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x16f5e7u, gp[ecx] + logic::layout::kFovDurationOffset, 4))), false);
                    if (!flags.cf) {
                        xmm[0] = xmm[1];
                        start_kind = Outcome::fov_kept_clamped_end;
                    } else {
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x16f5f2u, gp[ecx] + logic::layout::kFovElapsedOffset, 4)));
                        xmm[1] = _mm_div_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x16f5f7u, gp[ecx] + logic::layout::kFovDurationOffset, 4))));
                        flags.scalar_compare(xmm[3], xmm[1], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[1] = xmm[3];
                        } else {
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x16f606u, logic::globals::kFloatOne, 4)));
                            flags.scalar_compare(xmm[1], xmm[0], false);
                            if (!flags.cf && !flags.zf) {
                                xmm[1] = xmm[0];
                            }
                        }
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x16f616u, gp[ecx] + logic::layout::kFovStartOffset, 4)));
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f61bu, gp[ecx] + logic::layout::kFovTargetOffset, 4)));
                        xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
                        xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
                        start_kind = Outcome::fov_kept_interpolated;
                    }
                }
            }
        }

        gp[edx] = sign_ext16(this->read(0x16f62cu, gp[esp] + 0x8u, 2));
        this->store(0x16f631u, gp[ecx] + logic::layout::kFovStartOffset, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[edx]));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16f63au, logic::globals::kSecondsPerTick, 4))));
        this->store(0x16f642u, gp[ecx] + logic::layout::kFovDurationOffset, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x16f647u, gp[esp] + 0x4u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16f64du, logic::globals::kDegreesToRadians, 4))));
        gp[eax] = gp[ecx] + logic::layout::kFovElapsedOffset;
        this->store(0x16f658u, gp[ecx] + logic::layout::kFovTargetOffset, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x16f65du, gp[esp] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ecx] = this->read(0x16f663u, gp[esp] + 0x8u, 4);
        gp[ecx] = flags.logic(gp[ecx] & logic::layout::kFloatExponentMask, 4);
        flags.minus(gp[ecx], logic::layout::kFloatExponentMask, 4);
        this->store(0x16f673u, gp[eax], 4, bits_f32(_mm_cvtss_f32(xmm[3])));

        bool invalid = flags.zf;
        if (!invalid) {
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x16f679u, logic::globals::kMinFovRadians, 4))), false);
            if (flags.cf) {
                invalid = true;
            } else {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x16f682u, logic::globals::kMaxFovRadians, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (flags.cf) invalid = true;
            }
        }

        if (invalid) {
            gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
            this->store(0x16f691u, gp[eax] + 0x0u, 4, gp[edx]);
            this->store(0x16f693u, gp[eax] + 0x4u, 4, gp[edx]);
            this->store(0x16f696u, gp[eax] + 0x8u, 4, gp[edx]);
            this->store(0x16f699u, gp[eax] + 0xcu, 4, gp[edx]);
            this->ret(0x16f69cu, 8u);
            this->publish(0x16f69cu);
            return Outcome::fov_cleared_invalid_target;
        }

        this->ret(0x16f69cu, 8u);
        this->publish(0x16f69cu);
        return start_kind;
    }
    void run() { this->reached(unsigned(set_scripted_camera_fov())); }
};

template<class State, class Reference>
bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x16f5a0u, 0x16f69cu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_campaign_camera_set_scripted_camera_fov_detail
