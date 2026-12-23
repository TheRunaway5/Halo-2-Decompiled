#pragma once
// Boundary adapter for campaign scripted camera BSP cluster resolution (16FD40).
// ABI: custom() -> eax=cluster_index or -1, RET 0.
#include "campaign/native_tu15_campaign_camera_resolve_scripted_camera_cluster_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>

namespace halo2::native_campaign_camera_resolve_scripted_camera_cluster_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_resolve_scripted_camera_cluster;
using Outcome = logic::campaign_camera_resolve_scripted_camera_cluster::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_RESOLVE_SCRIPTED_CAMERA_CLUSTER");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_RESOLVE_SCRIPTED_CAMERA_CLUSTER");
    return v;
}
enum Branch : unsigned {
    unsupported_mode,
    point_leaf_missing,
    point_cluster_resolved,
    animated_pose_failed,
    animated_cluster_resolved,
    object_camera_missing,
    object_cluster_resolved,
    branch_count,
};
static_assert(unsigned(Outcome::object_cluster_resolved) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera resolve scripted camera cluster"}; return v; }

template<class State, class Dispatch, class BranchFn>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    BranchFn &branch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, BranchFn &b)
        : Port<State>(s, c, t, {}), dispatch_fn(d), branch_fn(b) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome finish_return(std::uint32_t site, Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = gp[esi];
        gp[esi] = this->pop(site);
        gp[esp] = flags.plus(gp[esp], 0x50u, 4);
        this->ret(site, 0u);
        this->publish(site);
        return outcome;
    }

    Outcome finish_leaf_lookup(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x16fdd2u, logic::globals::kCollisionBspPtr, 4);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->call(0x16fddau, 0x16fddfu, logic::kBspFindLeafTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kBspFindLeafTarget, 0x16fddau); });
        this->call(0x16fddfu, 0x16fde4u, logic::kResolveLeafClusterTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kResolveLeafClusterTarget, 0x16fddfu); });
        gp[esi] = gp[eax];
        return finish_return(0x16fdecu, outcome);
    }

    Outcome resolve_scripted_camera_cluster() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        gp[ecx] = this->read(0x16fd40u, logic::globals::kScriptedCameraGlobalsPtr, 4);
        gp[eax] = sign_ext16(this->read(0x16fd46u, gp[ecx] + logic::layout::kCameraModeWordOffset, 2));
        gp[esp] = flags.minus(gp[esp], 0x50u, 4);
        this->push(0x16fd4du, gp[esi]);
        gp[esi] = flags.logic(gp[esi] | logic::layout::kInvalidIndex, 4);
        gp[eax] = flags.increment(gp[eax], 4, true);
        flags.minus(gp[eax], 3u, 4);
        if (!flags.cf && !flags.zf) {
            return finish_return(0x16fdecu, Outcome::unsupported_mode);
        }

        const std::uint32_t raw_target = this->read(0x16fd5bu, logic::globals::kModeJumpTable + gp[eax] * 4u, 4);
        switch (branch_fn(raw_target, this->s.image)) {
        case logic::layout::kModeJumpCasePoint:
            gp[edx] = gp[ecx] + logic::layout::kPointModePosOffset;
            [[fallthrough]];
        case logic::layout::kModeJumpCaseSpline: {
            if (branch_fn(raw_target, this->s.image) == logic::layout::kModeJumpCaseSpline) {
                gp[edx] = gp[ecx] + logic::layout::kSplineModePosOffset;
            }
            gp[ecx] = this->read(0x16fd6au, logic::globals::kCollisionBspPtr, 4);
            gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
            this->call(0x16fd72u, 0x16fd77u, logic::kBspFindLeafTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kBspFindLeafTarget, 0x16fd72u); });
            flags.minus(gp[eax], logic::layout::kInvalidIndex, 4);
            if (flags.zf) {
                gp[esi] = flags.logic(gp[esi] | logic::layout::kInvalidIndex, 4);
                return finish_return(0x16fd99u, Outcome::point_leaf_missing);
            }
            gp[ecx] = this->read(0x16fd7cu, logic::globals::kStructureBspPtr, 4);
            gp[edx] = this->read(0x16fd82u, gp[ecx] + logic::layout::kBspLeavesPtrOffset, 4);
            gp[esi] = sign_ext16(this->read(0x16fd85u, gp[edx] + gp[eax] * logic::layout::kLeafStride, 2));
            return finish_return(0x16fd8fu, Outcome::point_cluster_resolved);
        }
        case logic::layout::kModeJumpCaseAnimated: {
            gp[eax] = gp[esp] + 0x4u;
            this->push(0x16fd9eu, gp[eax]);
            gp[ecx] = gp[esp] + 0x24u;
            this->push(0x16fda3u, gp[ecx]);
            this->call(0x16fda4u, 0x16fda9u, logic::kEvaluateAnimatedPoseTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kEvaluateAnimatedPoseTarget, 0x16fda4u); });
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (flags.zf) {
                return finish_return(0x16fdecu, Outcome::animated_pose_failed);
            }
            gp[edx] = gp[esp] + 0x48u;
            return finish_leaf_lookup(Outcome::animated_cluster_resolved);
        }
        case logic::layout::kModeJumpCaseObject: {
            this->call(0x16fdb3u, 0x16fdb8u, logic::kGetCinematicObjectTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kGetCinematicObjectTarget, 0x16fdb3u); });
            flags.minus(gp[eax], logic::layout::kInvalidIndex, 4);
            if (flags.zf) {
                return finish_return(0x16fdecu, Outcome::object_camera_missing);
            }
            gp[edx] = gp[esp] + 0x14u;
            this->push(0x16fdc1u, gp[edx]);
            gp[ecx] = gp[esp] + 0xcu;
            this->push(0x16fdc6u, gp[ecx]);
            gp[ecx] = gp[eax];
            this->call(0x16fdc9u, 0x16fdceu, logic::kObjectGetCameraOriginTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kObjectGetCameraOriginTarget, 0x16fdc9u); });
            gp[edx] = gp[esp] + 0x8u;
            return finish_leaf_lookup(Outcome::object_cluster_resolved);
        }
        default:
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    void run() { this->reached(unsigned(resolve_scripted_camera_cluster())); }
};

template<class State, class Reference, class Dispatch, class BranchFn>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch, BranchFn &&branch_fn) {
    return run_owner(
        s, 0x16fd40u, 0x16fdecu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch, BranchFn>{v, c, t, dispatch, branch_fn}; });
}
} // namespace halo2::native_campaign_camera_resolve_scripted_camera_cluster_detail
