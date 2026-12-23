#pragma once
// Boundary adapter for UI camera transition state reset, 231048
// (native_tu15_ui_script_startup_reset_ui_camera_transition_systems.hpp).
// ABI: void -> calls 2C390(0x50ECA8), sets [0x50ECA8]=-1 and [0x50ECAC]=0x2316E7, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_ui_camera_transition_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_ui_camera_transition_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_ui_camera_transition;
using Access = logic::ui_script_startup_reset_ui_camera_transition::Access;
using Outcome = logic::ui_script_startup_reset_ui_camera_transition::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_UI_CAMERA_TRANSITION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_UI_CAMERA_TRANSITION"); return v; }
enum Branch : unsigned { reset, branch_count };
static_assert(unsigned(Outcome::reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset UI camera transition"}; return v; }

inline constexpr std::uint32_t sites[]{0x231052u, 0x231052u, 0x231059u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::callback_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void call_clear_transition(std::uint32_t state_addr) {
        this->at(0x231048u);
        this->gp[eax] = state_addr;
        this->call(0x23104du, 0x231052u, logic::kClearTransitionTarget,
                   [&](State &v) { route(v, logic::kClearTransitionTarget, 0x23104du, false); });
    }

    std::uint32_t or_invalid(std::uint32_t prev) {
        return this->flags.logic(prev | logic::kInvalidState, 4);
    }

    void finish() {
        this->ret(0x231063u, 0u);
        this->publish(0x231063u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_ui_camera_transition::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x231048u, 0x231063u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_ui_camera_transition_detail
