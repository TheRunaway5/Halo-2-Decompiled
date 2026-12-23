#pragma once
// Boundary adapter for UI runtime subsystem initialization sequence, 1410A7
// (native_tu15_ui_script_startup_init_ui_runtime_subsystems_systems.hpp).
// ABI: void -> calls 1976CF, 168BA3, tail-calls 232A33.
#include "ui/native_tu15_ui_script_startup_init_ui_runtime_subsystems_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_ui_runtime_subsystems_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_ui_runtime_subsystems;
using Access = logic::ui_script_startup_init_ui_runtime_subsystems::Access;
using Outcome = logic::ui_script_startup_init_ui_runtime_subsystems::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_UI_RUNTIME_SUBSYSTEMS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_UI_RUNTIME_SUBSYSTEMS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init UI runtime subsystems"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x1410a7u; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void call_init_ui_globals() {
        this->call(0x1410a7u, 0x1410acu, logic::kInitUiGlobalsTarget,
                   [&](State &v) { route(v, logic::kInitUiGlobalsTarget, 0x1410a7u, false); });
    }

    void call_init_bitmap_cache() {
        this->call(0x1410acu, 0x1410b1u, logic::kInitBitmapCacheTarget,
                   [&](State &v) { route(v, logic::kInitBitmapCacheTarget, 0x1410acu, false); });
    }

    void tail_call_init_ui_input() {
        this->at(0x1410b1u);
        this->enter(logic::kInitUiInputStateTarget,
                    [&](State &v) { route(v, logic::kInitUiInputStateTarget, 0x1410b1u, true); });
        this->publish(0x1410b1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_ui_runtime_subsystems::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1410a7u, 0x1410b1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_ui_runtime_subsystems_detail
