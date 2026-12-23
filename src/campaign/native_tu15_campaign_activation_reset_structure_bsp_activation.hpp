#pragma once
// Boundary adapter for campaign activation structure BSP activation reset (22680).
// ABI: void -> calls 15B50, calls 1E1A0, tail-calls 36AA0.
#include "campaign/native_tu15_campaign_activation_reset_structure_bsp_activation_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_reset_structure_bsp_activation_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_reset_structure_bsp_activation;
using Outcome = logic::campaign_activation_reset_structure_bsp_activation::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_RESET_STRUCTURE_BSP_ACTIVATION");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_STRUCTURE_BSP_ACTIVATION");
    return v;
}
enum Branch : unsigned {
    reset_complete,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation reset structure bsp activation"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    Outcome reset_structure_bsp_activation() {
        this->call(0x22680u, 0x22685u, logic::kInitPortalClustersTarget,
                   [&](State &v) { route(v, logic::kInitPortalClustersTarget, 0x22680u, false); });
        this->call(0x22685u, 0x2268au, logic::kResetClusterVisibilityTarget,
                   [&](State &v) { route(v, logic::kResetClusterVisibilityTarget, 0x22685u, false); });
        this->at(0x2268au);
        this->enter(logic::kResetLightVolumesTarget,
                    [&](State &v) { route(v, logic::kResetLightVolumesTarget, 0x2268au, true); });
        this->publish(0x2268au);
        return Outcome::reset_complete;
    }

    void run() {
        this->reached(unsigned(reset_structure_bsp_activation()));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x22680u, 0x2268au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_activation_reset_structure_bsp_activation_detail
