#pragma once
// Boundary adapter for campaign activation HS globals reset and lock wrapper (D7370).
// ABI: void -> pushes 0x45EF94, calls 1F1880, conditionally calls D7B80, tail-dispatches 1F1900.
#include "campaign/native_tu15_campaign_activation_reset_hs_globals_and_lock_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_reset_hs_globals_and_lock_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_reset_hs_globals_and_lock;
using Outcome = logic::campaign_activation_reset_hs_globals_and_lock::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_RESET_HS_GLOBALS_AND_LOCK");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_HS_GLOBALS_AND_LOCK");
    return v;
}
enum Branch : unsigned {
    null_state_reset,
    inactive_flag_reset,
    uninitialized_flag_reset,
    already_active_skip_reset,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation reset hs globals and lock"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    Outcome reset_hs_globals_and_lock() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0xd7370u, logic::globals::kLockTagAddress);
        this->call(0xd7375u, 0xd737au, logic::kAcquireLockTarget,
                   [&](State &v) { route(v, logic::kAcquireLockTarget, 0xd7375u, false); });
        gp[eax] = this->read(0xd737au, logic::globals::kHsGlobalsStatePtr, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        Outcome outcome = Outcome::already_active_skip_reset;
        bool need_reset = false;
        if (flags.zf) {
            need_reset = true;
            outcome = Outcome::null_state_reset;
        } else {
            const std::uint32_t active = this->read(0xd7383u, gp[eax] + logic::layout::kActiveFlagOffset, 1) & 0xffu;
            gp[ecx] = (gp[ecx] & 0xffffff00u) | active;
            flags.logic(gp[ecx] & 0xffu, 1);
            if (flags.zf) {
                need_reset = true;
                outcome = Outcome::inactive_flag_reset;
            } else {
                const std::uint32_t init = this->read(0xd738au, gp[eax] + logic::layout::kInitializedFlagOffset, 1) & 0xffu;
                gp[ecx] = (gp[ecx] & 0xffffff00u) | init;
                flags.logic(gp[ecx] & 0xffu, 1);
                if (flags.zf) {
                    need_reset = true;
                    outcome = Outcome::uninitialized_flag_reset;
                }
            }
        }
        if (need_reset) {
            this->call(0xd7391u, 0xd7396u, logic::kResetHsGlobalsTarget,
                       [&](State &v) { route(v, logic::kResetHsGlobalsTarget, 0xd7391u, false); });
        }
        this->at(0xd7396u);
        this->enter(logic::kReleaseLockTarget,
                    [&](State &v) { route(v, logic::kReleaseLockTarget, 0xd7396u, true); });
        this->publish(0xd7396u);
        return outcome;
    }

    void run() {
        this->reached(unsigned(reset_hs_globals_and_lock()));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xd7370u, 0xd7396u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_activation_reset_hs_globals_and_lock_detail
