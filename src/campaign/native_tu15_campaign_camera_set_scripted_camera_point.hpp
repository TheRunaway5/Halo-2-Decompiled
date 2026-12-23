#pragma once
// Boundary adapter for campaign scripted camera point configuration (16F150).
// ABI: custom(dx=point_index, [esp+4]=ticks, [esp+8]=attach_object), RET 8.
#include "campaign/native_tu15_campaign_camera_set_scripted_camera_point_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_set_scripted_camera_point_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_set_scripted_camera_point;
using Outcome = logic::campaign_camera_set_scripted_camera_point::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_SET_SCRIPTED_CAMERA_POINT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_SET_SCRIPTED_CAMERA_POINT");
    return v;
}
enum Branch : unsigned {
    negative_index,
    index_out_of_range,
    world_space_point,
    attached_mode_a,
    attached_mode_b,
    attached_mode_c,
    branch_count,
};
static_assert(unsigned(Outcome::attached_mode_c) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera set scripted camera point"}; return v; }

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

    Outcome finish_commit(Outcome outcome, bool reload_handle) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        if (reload_handle) {
            gp[ecx] = this->read(0x16f243u, gp[esp] + 0x50u, 4);
        }
        this->push(0x16f247u, 0u);
        this->store(0x16f249u, gp[esi] + 0x3cu, 4, gp[ecx]);
        this->call(0x16f24cu, 0x16f251u, logic::kResetDirectorCameraTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kResetDirectorCameraTarget, 0x16f24cu); });
        this->push(0x16f251u, logic::layout::kCameraUpdateEpsilonBits);
        this->call(0x16f256u, 0x16f25bu, logic::kUpdatePlayerCamerasTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kUpdatePlayerCamerasTarget, 0x16f256u); });
        gp[edi] = this->pop(0x16f25bu);
        gp[ebp] = this->pop(0x16f25cu);
        gp[ebx] = this->pop(0x16f25du);
        gp[esi] = this->pop(0x16f25eu);
        gp[esp] = flags.plus(gp[esp], 0x38u, 4);
        this->ret(0x16f262u, 8u);
        this->publish(0x16f262u);
        return outcome;
    }

    Outcome set_scripted_camera_point() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[ecx] = this->read(0x16f150u, logic::globals::kScenarioTagPtr, 4);
        gp[esp] = flags.minus(gp[esp], 0x38u, 4);
        flags.logic((gp[edx] & 0xffffu) & (gp[edx] & 0xffffu), 2);
        if (flags.sf != flags.of) {
            gp[esp] = flags.plus(gp[esp], 0x38u, 4);
            this->ret(0x16f262u, 8u);
            this->publish(0x16f262u);
            return Outcome::negative_index;
        }

        gp[eax] = sign_ext16(gp[edx]);
        this->push(0x16f165u, gp[esi]);
        flags.minus(gp[eax], this->read(0x16f166u, gp[ecx] + logic::layout::kScenarioCameraPointCountOffset, 4), 4);
        if (flags.sf == flags.of) {
            gp[esi] = this->pop(0x16f25eu);
            gp[esp] = flags.plus(gp[esp], 0x38u, 4);
            this->ret(0x16f262u, 8u);
            this->publish(0x16f262u);
            return Outcome::index_out_of_range;
        }

        gp[esi] = this->read(0x16f172u, gp[ecx] + logic::layout::kScenarioCameraPointPtrOffset, 4);
        gp[eax] = flags.shift(gp[eax], 6u, 4);
        gp[eax] = flags.plus(gp[eax], gp[esi], 4);
        gp[esi] = this->read(0x16f17du, logic::globals::kScriptedCameraGlobalsPtr, 4);
        gp[ecx] = 1u;
        this->store(0x16f188u, gp[esi] + 0x2u, 2, gp[ecx] & 0xffffu);
        this->store(0x16f18cu, gp[esi] + 0x1u, 1, gp[ecx] & 0xffu);
        gp[ecx] = sign_ext16(this->read(0x16f18fu, gp[esp] + 0x40u, 2));
        xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[ecx]));
        gp[ecx] = sign_ext16(this->read(0x16f198u, gp[eax] + 0x2u, 2));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16f19cu, logic::globals::kSecondsPerTick, 4))));
        this->store(0x16f1a4u, gp[esi] + 0x42u, 2, gp[ecx] & 0xffffu);
        this->store(0x16f1a8u, gp[esi] + 0x40u, 2, gp[edx] & 0xffffu);
        this->push(0x16f1acu, gp[ebx]);
        this->push(0x16f1adu, gp[ebp]);
        gp[edx] = gp[eax] + 0x28u;
        this->push(0x16f1b1u, gp[edi]);
        gp[edi] = this->read(0x16f1b2u, gp[edx] + 0x0u, 4);
        gp[ebp] = gp[esi] + 0x18u;
        gp[ecx] = gp[ebp];
        this->store(0x16f1b9u, gp[ecx] + 0x0u, 4, gp[edi]);
        gp[edi] = this->read(0x16f1bbu, gp[edx] + 0x4u, 4);
        this->store(0x16f1beu, gp[ecx] + 0x4u, 4, gp[edi]);
        gp[edx] = this->read(0x16f1c1u, gp[edx] + 0x8u, 4);
        this->store(0x16f1c4u, gp[ecx] + 0x8u, 4, gp[edx]);
        gp[edi] = gp[esi] + 0x30u;
        gp[ebx] = gp[esi] + 0x24u;
        gp[eax] = flags.plus(gp[eax], 0x34u, 4);
        gp[ecx] = gp[edi];
        gp[edx] = gp[ebx];
        this->store(0x16f1d4u, gp[esp] + 0x4cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x16f1dau, 0x16f1dfu, logic::kEulerToBasisTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kEulerToBasisTarget, 0x16f1dau); });

        gp[eax] = this->read(0x16f1dfu, logic::globals::kGameTimeGlobalsPtr, 4);
        gp[ecx] = sign_ext16(this->read(0x16f1e4u, gp[eax] + 0x2u, 2));
        xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[ecx]));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16f1ecu, gp[esp] + 0x4cu, 4))));
        this->store(0x16f1f2u, gp[esp] + 0x4cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        fp.push(static_cast<long double>(as_f32(this->read(0x16f1f8u, gp[esp] + 0x4cu, 4))));
        fp.status &= ~0x200u;
        this->store(0x16f1fcu, gp[esp] + 0x10u, 4, native_tu15_x87::integer_spill(fp.st(0), fp.status));
        fp.pop();

        gp[ecx] = this->read(0x16f200u, gp[esp] + 0x50u, 4);
        flags.minus(gp[ecx], logic::layout::kInvalidHandle, 4);
        gp[edx] = this->read(0x16f207u, gp[esp] + 0x10u, 4);
        this->store(0x16f20bu, gp[esi] + 0x14u, 4, gp[edx]);
        if (flags.zf) {
            return finish_commit(Outcome::world_space_point, false);
        }

        gp[eax] = sign_ext16(this->read(0x16f210u, gp[esi] + 0x42u, 2));
        const std::uint32_t raw_target = this->read(0x16f214u, logic::globals::kAttachModeJumpTable + gp[eax] * 4u, 4);
        switch (branch_fn(raw_target, this->s.image)) {
        case logic::layout::kAttachCaseLocalOffset: {
            gp[eax] = gp[esp] + 0x14u;
            this->call(0x16f21fu, 0x16f224u, logic::kCopyObjectCameraBlockTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kCopyObjectCameraBlockTarget, 0x16f21fu); });
            gp[edx] = gp[ebx];
            gp[eax] = gp[ebx];
            gp[ecx] = gp[esp] + 0x14u;
            this->call(0x16f22cu, 0x16f231u, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f22cu); });
            gp[edx] = gp[edi];
            gp[eax] = gp[edi];
            this->call(0x16f235u, 0x16f23au, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f235u); });
            gp[edx] = gp[ebp];
            gp[eax] = gp[ebp];
            this->call(0x16f23eu, 0x16f243u, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f23eu); });
            return finish_commit(Outcome::attached_mode_a, true);
        }
        case logic::layout::kAttachCaseWorldOnly:
            return finish_commit(Outcome::world_space_point, false);
        case logic::layout::kAttachCaseTransform: {
            gp[eax] = gp[esp] + 0x14u;
            this->call(0x16f269u, 0x16f26eu, logic::kCopyObjectCameraBlockTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kCopyObjectCameraBlockTarget, 0x16f269u); });
            gp[ecx] = gp[esp] + 0x14u;
            this->push(0x16f272u, gp[ecx]);
            gp[edx] = gp[ebp];
            gp[eax] = gp[ebp];
            this->call(0x16f277u, 0x16f27cu, logic::kTransformPointTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformPointTarget, 0x16f277u); });
            gp[edx] = gp[ebx];
            gp[eax] = gp[ebx];
            gp[ecx] = gp[esp] + 0x14u;
            this->call(0x16f284u, 0x16f289u, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f284u); });
            gp[edx] = gp[edi];
            gp[eax] = gp[edi];
            this->call(0x16f28du, 0x16f292u, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f28du); });
            this->store(0x16f292u, gp[esp] + 0x50u, 4, logic::layout::kInvalidHandle);
            return finish_commit(Outcome::attached_mode_b, true);
        }
        case logic::layout::kAttachCaseRelativeBasis: {
            gp[eax] = gp[esp] + 0x14u;
            this->call(0x16f2a0u, 0x16f2a5u, logic::kCopyObjectCameraBlockTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kCopyObjectCameraBlockTarget, 0x16f2a0u); });
            gp[edx] = gp[ebx];
            gp[eax] = gp[ebx];
            gp[ecx] = gp[esp] + 0x14u;
            this->call(0x16f2adu, 0x16f2b2u, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f2adu); });
            gp[edx] = gp[edi];
            gp[eax] = gp[edi];
            this->call(0x16f2b6u, 0x16f2bbu, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f2b6u); });
            gp[edx] = gp[ebp];
            gp[eax] = gp[ebp];
            this->call(0x16f2bfu, 0x16f2c4u, logic::kTransformVectorInverseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kTransformVectorInverseTarget, 0x16f2bfu); });
            gp[ecx] = this->read(0x16f2c4u, gp[esp] + 0x3cu, 4);
            gp[eax] = gp[esi] + 0x44u;
            gp[edx] = gp[eax];
            this->store(0x16f2cdu, gp[edx] + 0x0u, 4, gp[ecx]);
            gp[ecx] = this->read(0x16f2cfu, gp[esp] + 0x40u, 4);
            this->store(0x16f2d3u, gp[edx] + 0x4u, 4, gp[ecx]);
            gp[ecx] = this->read(0x16f2d6u, gp[esp] + 0x44u, 4);
            this->store(0x16f2dau, gp[edx] + 0x8u, 4, gp[ecx]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x16f2ddu, gp[edi] + 0x4u, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x16f2e2u, gp[edi] + 0x0u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x16f2e6u, gp[ebx] + 0x4u, 4))));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16f2ebu, gp[ebx] + 0x0u, 4))));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x16f2efu, gp[edi] + 0x8u, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f2f4u, gp[ebx] + 0x0u, 4))));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x16f2f8u, gp[ebx] + 0x8u, 4)));
            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x16f2fdu, gp[edi] + 0x4u, 4))));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x16f306u, gp[edi] + 0x0u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x16f30au, gp[ebx] + 0x8u, 4))));
            xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x16f313u, gp[ebx] + 0x4u, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x16f318u, gp[edi] + 0x8u, 4))));
            gp[eax] = flags.plus(gp[eax], 0xcu, 4);
            xmm[2] = _mm_sub_ss(xmm[2], xmm[3]);
            this->store(0x16f324u, gp[eax] + 0x0u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            this->store(0x16f328u, gp[eax] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x16f32du, gp[eax] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->call(0x16f332u, 0x16f337u, logic::kNormalizeBasisTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kNormalizeBasisTarget, 0x16f332u); });
            return finish_commit(Outcome::attached_mode_c, true);
        }
        default:
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    void run() { this->reached(unsigned(set_scripted_camera_point())); }
};

template<class State, class Reference, class Dispatch, class BranchFn>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch, BranchFn &&branch_fn) {
    return run_owner(
        s, 0x16f150u, 0x16f337u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch, BranchFn>{v, c, t, dispatch, branch_fn}; });
}
} // namespace halo2::native_campaign_camera_set_scripted_camera_point_detail
