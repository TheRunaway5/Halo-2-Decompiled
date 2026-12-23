#pragma once
// Boundary adapter for campaign camera controller tick (172CF0).
// ABI: custom(edi=player_camera_index), RET 0.
#include "campaign/native_tu15_campaign_camera_tick_camera_controller_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_tick_camera_controller_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_tick_camera_controller;
using Outcome = logic::campaign_camera_tick_camera_controller::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_TICK_CAMERA_CONTROLLER");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_TICK_CAMERA_CONTROLLER");
    return v;
}
enum Branch : unsigned {
    controller_blocked,
    ticked_all_positive,
    ticked_with_clamped_timer,
    branch_count,
};
static_assert(unsigned(Outcome::ticked_with_clamped_timer) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera tick camera controller"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome tick_camera_controller() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[eax] = gp[edi];
        gp[eax] = flags.product(gp[eax], logic::layout::kCameraSlotStride);
        gp[edx] = this->read(0x172cf8u, logic::globals::kCameraSlotFlagsPtrBase + gp[eax], 4);
        gp[ecx] = logic::globals::kCameraSlotsBase + gp[eax];
        flags.logic(this->read(0x172d04u, gp[edx], 1) & logic::layout::kBlockedFlagBit, 1);
        this->push(0x172d07u, gp[esi]);
        gp[esi] = gp[ecx] + logic::layout::kTimersOffset;
        if (!flags.zf) {
            gp[esi] = this->pop(0x172d6eu);
            this->ret(0x172d6fu, 0u);
            this->publish(0x172d6fu);
            return Outcome::controller_blocked;
        }

        gp[edx] = gp[ecx] + logic::layout::kDiffOutOffset;
        gp[eax] = gp[ecx] + logic::layout::kPoseAOffset;
        gp[ecx] = flags.plus(gp[ecx], logic::layout::kPoseBOffset, 4);
        this->call(0x172d1fu, 0x172d24u, logic::kDiffPoseStateTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kDiffPoseStateTarget, 0x172d1fu); });

        this->push(0x172d24u, gp[edi]);
        this->call(0x172d25u, 0x172d2au, logic::kStepPrimaryTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kStepPrimaryTarget, 0x172d25u); });

        gp[eax] = gp[edi];
        this->call(0x172d2cu, 0x172d31u, logic::kEvalCubicSplinesTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kEvalCubicSplinesTarget, 0x172d2cu); });

        gp[eax] = gp[edi];
        this->call(0x172d33u, 0x172d38u, logic::kStepSecondaryTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kStepSecondaryTarget, 0x172d33u); });

        gp[eax] = gp[edi];
        this->call(0x172d3au, 0x172d3fu, logic::kStepTertiaryTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kStepTertiaryTarget, 0x172d3au); });

        xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
        gp[eax] = logic::layout::kTimerCount;
        bool clamped = false;
        for (;;) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x172d50u, gp[esi], 4)));
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x172d54u, logic::globals::kCameraDtFloat, 4))));
            flags.scalar_compare(xmm[0], xmm[1], false);
            if (flags.cf || flags.zf) {
                xmm[0] = xmm[1];
                clamped = true;
            }
            this->store(0x172d64u, gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[esi] = flags.plus(gp[esi], 4u, 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf) break;
        }

        gp[esi] = this->pop(0x172d6eu);
        this->ret(0x172d6fu, 0u);
        this->publish(0x172d6fu);
        return clamped ? Outcome::ticked_with_clamped_timer : Outcome::ticked_all_positive;
    }
    void run() { this->reached(unsigned(tick_camera_controller())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x172cf0u, 0x172d6fu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_tick_camera_controller_detail
