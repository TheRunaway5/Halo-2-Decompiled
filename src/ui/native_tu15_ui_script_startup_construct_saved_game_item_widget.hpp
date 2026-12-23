#pragma once
// Boundary adapter for saved-game item widget constructor, 23C1AE
// (native_tu15_ui_script_startup_construct_saved_game_item_widget_systems.hpp).
// ABI: ecx = widget -> calls 23B823, sets vtable 0x465CA0, returns widget, RET 0.
#include "ui/native_tu15_ui_script_startup_construct_saved_game_item_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_saved_game_item_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_saved_game_item_widget;
using Access = logic::ui_script_startup_construct_saved_game_item_widget::Access;
using Outcome = logic::ui_script_startup_construct_saved_game_item_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_ITEM_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_ITEM_WIDGET"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct saved game item widget"}; return v; }

inline constexpr std::uint32_t sites[]{0x23c1b5u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vtable_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t construct_base() {
        this->at(0x23c1aeu);
        this->gp[edx] = this->gp[ecx];
        this->call(0x23c1b0u, 0x23c1b5u, logic::kBaseWidgetCtorTarget,
                   [&](State &v) { route(v, logic::kBaseWidgetCtorTarget, 0x23c1b0u, false); });
        return this->gp[edx];
    }

    void finish(std::uint32_t widget) {
        this->at(0x23c1bbu);
        this->gp[eax] = widget;
        this->ret(0x23c1bdu, 0u);
        this->publish(0x23c1bdu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_saved_game_item_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x23c1aeu, 0x23c1bdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_construct_saved_game_item_widget_detail
