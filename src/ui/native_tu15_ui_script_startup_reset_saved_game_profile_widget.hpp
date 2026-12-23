#pragma once
// Boundary adapter for saved-game profile widget reset, 23BE6B
// (native_tu15_ui_script_startup_reset_saved_game_profile_widget_systems.hpp).
// ABI: ecx = widget -> zeroes [ecx+0x38], tail-calls 23B844.
#include "ui/native_tu15_ui_script_startup_reset_saved_game_profile_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_saved_game_profile_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_saved_game_profile_widget;
using Access = logic::ui_script_startup_reset_saved_game_profile_widget::Access;
using Outcome = logic::ui_script_startup_reset_saved_game_profile_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_PROFILE_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_PROFILE_WIDGET"); return v; }
enum Branch : unsigned { reset, branch_count };
static_assert(unsigned(Outcome::reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset saved game profile widget"}; return v; }

inline constexpr std::uint32_t sites[]{0x23be6bu, 0x23be6bu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::profile_handle_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t widget_ptr() const { return this->gp[ecx]; }

    std::uint32_t and_zero(std::uint32_t prev) {
        return this->flags.logic(prev & 0u, 4);
    }

    void tail_call_reset_base() {
        this->at(0x23be6fu);
        this->enter(logic::kResetBaseWidgetTarget,
                    [&](State &v) { route(v, logic::kResetBaseWidgetTarget, 0x23be6fu, true); });
        this->publish(0x23be6fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_saved_game_profile_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x23be6bu, 0x23be6fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_saved_game_profile_widget_detail
