#pragma once
// Boundary adapter for campaign camera BSP leaf-to-cluster lookup (11E720).
// ABI: custom(eax=leaf_index) -> eax=cluster_index (sign-extended int16 or -1), RET 0.
#include "campaign/native_tu15_campaign_camera_resolve_leaf_cluster_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_campaign_camera_resolve_leaf_cluster_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_resolve_leaf_cluster;
using Outcome = logic::campaign_camera_resolve_leaf_cluster::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_RESOLVE_LEAF_CLUSTER");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_RESOLVE_LEAF_CLUSTER");
    return v;
}
enum Branch : unsigned {
    invalid_leaf,
    resolved_cluster,
    branch_count,
};
static_assert(unsigned(Outcome::resolved_cluster) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera resolve leaf cluster"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome resolve_leaf_cluster() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        flags.minus(gp[eax], logic::layout::kInvalidLeafIndex, 4);
        if (flags.zf) {
            gp[eax] = flags.logic(gp[eax] | logic::layout::kInvalidLeafIndex, 4);
            this->ret(0x11e736u, 0u);
            this->publish(0x11e736u);
            return Outcome::invalid_leaf;
        }

        gp[ecx] = this->read(0x11e725u, logic::globals::kStructureBspPtr, 4);
        gp[edx] = this->read(0x11e72bu, gp[ecx] + logic::layout::kBspLeavesPtrOffset, 4);
        gp[eax] = sign_ext16(this->read(0x11e72eu, gp[edx] + gp[eax] * logic::layout::kLeafStride, 2));
        this->ret(0x11e732u, 0u);
        this->publish(0x11e732u);
        return Outcome::resolved_cluster;
    }
    void run() { this->reached(unsigned(resolve_leaf_cluster())); }
};

template<class State, class Reference>
bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x11e720u, 0x11e736u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_campaign_camera_resolve_leaf_cluster_detail
