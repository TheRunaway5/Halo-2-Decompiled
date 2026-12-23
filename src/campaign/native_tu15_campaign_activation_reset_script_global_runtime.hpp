#pragma once
// Boundary adapter for campaign activation script global runtime reset (11E550).
// ABI: void -> zeroes 0x343 dwords from 0x505E90 (honoring DF), sets byte [0x505E90]=1, tail-calls 219F90.
#include "campaign/native_tu15_campaign_activation_reset_script_global_runtime_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_reset_script_global_runtime_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_reset_script_global_runtime;
using Outcome = logic::campaign_activation_reset_script_global_runtime::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_RESET_SCRIPT_GLOBAL_RUNTIME");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_SCRIPT_GLOBAL_RUNTIME");
    return v;
}
enum Branch : unsigned {
    cleared_forward,
    cleared_backward,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation reset script global runtime"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    Outcome reset_script_global_runtime() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x11e550u, gp[edi]);
        gp[ecx] = logic::layout::kClearDwordCount;
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        gp[edi] = logic::globals::kScriptGlobalRuntimeBase;
        const bool backward = (this->s.other_flags & 1024u) != 0u;
        const std::uint32_t delta = backward ? 0xfffffffcu : 4u;
        while (gp[ecx] != 0u) {
            this->store(0x11e55du, gp[edi], 4, gp[eax]);
            gp[edi] += delta;
            --gp[ecx];
        }
        this->store(0x11e55fu, logic::globals::kScriptGlobalRuntimeBase, 1, logic::layout::kInitializedFlag);
        gp[edi] = this->pop(0x11e566u);
        this->at(0x11e567u);
        this->enter(logic::kPostResetTarget,
                    [&](State &v) { route(v, logic::kPostResetTarget, 0x11e567u, true); });
        this->publish(0x11e567u);
        return backward ? Outcome::cleared_backward : Outcome::cleared_forward;
    }

    void run() {
        this->reached(unsigned(reset_script_global_runtime()));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x11e550u, 0x11e567u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_activation_reset_script_global_runtime_detail
