#pragma once
// Boundary adapter for campaign activation active zone set flag clear (3F2A0).
// ABI: void -> writes dword [0x515F18] = 0, RET 0.
#include "campaign/native_tu15_campaign_activation_clear_active_zone_set_flag_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_clear_active_zone_set_flag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_clear_active_zone_set_flag;
using Outcome = logic::campaign_activation_clear_active_zone_set_flag::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_CLEAR_ACTIVE_ZONE_SET_FLAG");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_CLEAR_ACTIVE_ZONE_SET_FLAG");
    return v;
}
enum Branch : unsigned {
    cleared,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation clear active zone set flag"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome clear_active_zone_set_flag() {
        this->store(0x3f2a0u, logic::globals::kActiveZoneSetFlag, 4, logic::values::kCleared);
        this->ret(0x3f2aau, 0u);
        this->publish(0x3f2aau);
        return Outcome::cleared;
    }

    void run() {
        this->reached(unsigned(clear_active_zone_set_flag()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x3f2a0u, 0x3f2aau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_clear_active_zone_set_flag_detail
