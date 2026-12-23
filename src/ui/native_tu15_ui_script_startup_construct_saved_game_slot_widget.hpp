#pragma once
// Boundary adapter for saved-game slot widget constructor, 23B813
// (native_tu15_ui_script_startup_construct_saved_game_slot_widget_systems.hpp).
// ABI: ecx = widget -> constructs profile widget via 23BE50, writes vtable 0x465C40, returns widget, RET 0.
#include "ui/native_tu15_ui_script_startup_construct_saved_game_slot_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_saved_game_slot_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_saved_game_slot_widget;
using Access = logic::ui_script_startup_construct_saved_game_slot_widget::Access;
using Outcome = logic::ui_script_startup_construct_saved_game_slot_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_SLOT_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_SLOT_WIDGET"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct saved game slot widget"}; return v; }

inline constexpr std::uint32_t sites[]{0x23b81au};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vtable_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t construct_profile_base() {
        this->at(0x23b813u);
        this->gp[edx] = this->gp[ecx];
        this->call(0x23b815u, 0x23b81au, logic::kProfileWidgetCtorTarget,
                   [&](State &v) { route(v, logic::kProfileWidgetCtorTarget, 0x23b815u, false); });
        return this->gp[edx];
    }

    void finish(std::uint32_t widget) {
        this->at(0x23b820u);
        this->gp[eax] = widget;
        this->ret(0x23b822u, 0u);
        this->publish(0x23b822u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_saved_game_slot_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x23b813u, 0x23b822u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_construct_saved_game_slot_widget_detail
