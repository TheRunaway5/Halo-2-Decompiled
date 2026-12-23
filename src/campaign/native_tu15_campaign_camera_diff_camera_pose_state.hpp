#pragma once
// Boundary adapter for campaign camera pose state differencing (173A10).
// ABI: custom(eax=pose_a_ptr, ecx=pose_b_ptr, edx=out_diff_ptr), RET 0.
#include "campaign/native_tu15_campaign_camera_diff_camera_pose_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_diff_camera_pose_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_diff_camera_pose_state;
using Outcome = logic::campaign_camera_diff_camera_pose_state::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_DIFF_CAMERA_POSE_STATE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_DIFF_CAMERA_POSE_STATE");
    return v;
}
enum Branch : unsigned {
    diffed_pose_state,
    branch_count,
};
static_assert(unsigned(Outcome::diffed_pose_state) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera diff camera pose state"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome diff_camera_pose_state() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        this->push(0x173a10u, gp[ebx]);
        this->push(0x173a11u, gp[ebp]);
        this->push(0x173a12u, gp[esi]);
        this->push(0x173a13u, gp[edi]);
        gp[edi] = gp[eax];
        gp[esi] = gp[ecx];
        gp[ebx] = gp[edx];
        gp[eax] = logic::layout::kScalarChannelCount;

        for (;;) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173a20u, gp[edi], 4)));
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173a24u, gp[esi], 4))));
            this->store(0x173a28u, gp[ebx], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[ebx] = flags.plus(gp[ebx], 4u, 4);
            gp[esi] = flags.plus(gp[esi], 4u, 4);
            gp[edi] = flags.plus(gp[edi], 4u, 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf) break;
        }

        gp[ebp] = logic::layout::kBasisDiffIterations;
        for (;;) {
            this->push(0x173a40u, gp[ebx]);
            gp[eax] = gp[edi] + logic::layout::kBasisUpOffset;
            gp[ecx] = gp[esi] + logic::layout::kBasisUpOffset;
            this->push(0x173a47u, gp[esi]);
            gp[edx] = gp[edi];
            this->call(0x173a4au, 0x173a4fu, logic::kComputeOrientationDeltaTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kComputeOrientationDeltaTarget, 0x173a4au); });
            gp[esi] = flags.plus(gp[esi], logic::layout::kBasisStride, 4);
            gp[edi] = flags.plus(gp[edi], logic::layout::kBasisStride, 4);
            gp[ebx] = flags.plus(gp[ebx], logic::layout::kOutBasisStride, 4);
            gp[ebp] = flags.increment(gp[ebp], 4, true);
            if (flags.zf) break;
        }

        gp[edi] = this->pop(0x173a5bu);
        gp[esi] = this->pop(0x173a5cu);
        gp[ebp] = this->pop(0x173a5du);
        gp[ebx] = this->pop(0x173a5eu);
        this->ret(0x173a5fu, 0u);
        this->publish(0x173a5fu);
        return Outcome::diffed_pose_state;
    }
    void run() { this->reached(unsigned(diff_camera_pose_state())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x173a10u, 0x173a5fu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_diff_camera_pose_state_detail
