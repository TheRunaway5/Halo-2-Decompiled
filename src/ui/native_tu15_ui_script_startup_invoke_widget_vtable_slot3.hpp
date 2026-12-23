#pragma once
// Boundary adapter for widget vtable slot-3 tail dispatch thunk, 23B861
// (native_tu15_ui_script_startup_invoke_widget_vtable_slot3_systems.hpp).
// ABI: ecx = widget -> tail-dispatches to (*widget)[3].
#include "ui/native_tu15_ui_script_startup_invoke_widget_vtable_slot3_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_invoke_widget_vtable_slot3_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_invoke_widget_vtable_slot3;
using Access = logic::ui_script_startup_invoke_widget_vtable_slot3::Access;
using Outcome = logic::ui_script_startup_invoke_widget_vtable_slot3::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INVOKE_WIDGET_VTABLE_SLOT3"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INVOKE_WIDGET_VTABLE_SLOT3"); return v; }
enum Branch : unsigned { dispatched, branch_count };
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup invoke widget vtable slot 3"}; return v; }

inline constexpr std::uint32_t sites[]{0x23b861u, 0x23b863u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot3_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::vtable_ptr_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t widget_ptr() const { return this->gp[ecx]; }

    void tail_dispatch(std::uint32_t target) {
        this->enter(target, [&](State &v) { route(v, target, 0x23b863u, true); });
        this->publish(0x23b863u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_invoke_widget_vtable_slot3::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x23b861u, 0x23b863u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_invoke_widget_vtable_slot3_detail
