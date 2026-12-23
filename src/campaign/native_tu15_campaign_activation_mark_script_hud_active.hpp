#pragma once
// Boundary adapter for campaign activation script HUD active flag mark (11F5D0).
// ABI: void -> writes byte [0x51DAFC] = 1, RET 0.
#include "campaign/native_tu15_campaign_activation_mark_script_hud_active_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_mark_script_hud_active_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_mark_script_hud_active;
using Outcome = logic::campaign_activation_mark_script_hud_active::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_MARK_SCRIPT_HUD_ACTIVE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_MARK_SCRIPT_HUD_ACTIVE");
    return v;
}
enum Branch : unsigned {
    marked,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation mark script hud active"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome mark_script_hud_active() {
        this->store(0x11f5d0u, logic::globals::kScriptHudActiveFlag, 1, logic::values::kActive);
        this->ret(0x11f5d7u, 0u);
        this->publish(0x11f5d7u);
        return Outcome::marked;
    }

    void run() {
        this->reached(unsigned(mark_script_hud_active()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x11f5d0u, 0x11f5d7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_mark_script_hud_active_detail
