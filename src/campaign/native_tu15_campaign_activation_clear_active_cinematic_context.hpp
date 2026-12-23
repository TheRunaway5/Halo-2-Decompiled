#pragma once
// Boundary adapter for campaign activation active cinematic context clear (2255F0).
// ABI: void -> eax = [0x48B8FC], clears [0x48B8FC] = 0 if nonzero, RET 0.
#include "campaign/native_tu15_campaign_activation_clear_active_cinematic_context_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_clear_active_cinematic_context_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_clear_active_cinematic_context;
using Outcome = logic::campaign_activation_clear_active_cinematic_context::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_CLEAR_ACTIVE_CINEMATIC_CONTEXT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_CLEAR_ACTIVE_CINEMATIC_CONTEXT");
    return v;
}
enum Branch : unsigned {
    already_clear,
    cleared,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation clear active cinematic context"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome clear_active_cinematic_context() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2255f0u, logic::globals::kActiveCinematicContext, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        Outcome outcome = Outcome::already_clear;
        if (!flags.zf) {
            this->store(0x2255f9u, logic::globals::kActiveCinematicContext, 4, logic::values::kCleared);
            outcome = Outcome::cleared;
        }
        this->ret(0x225603u, 0u);
        this->publish(0x225603u);
        return outcome;
    }

    void run() {
        this->reached(unsigned(clear_active_cinematic_context()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x2255f0u, 0x225603u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_clear_active_cinematic_context_detail
