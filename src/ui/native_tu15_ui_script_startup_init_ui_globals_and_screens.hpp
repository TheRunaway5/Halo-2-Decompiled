#pragma once
// Boundary adapter for UI global flags & screens initialization, 1976CF
// (native_tu15_ui_script_startup_init_ui_globals_and_screens_systems.hpp).
// ABI: void -> allocates 3-byte flags, clears 0x4FADB0..1, calls 25A71C/25B5CA/1AB975, tail-calls 13BC10.
#include "ui/native_tu15_ui_script_startup_init_ui_globals_and_screens_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_ui_globals_and_screens_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_ui_globals_and_screens;
using Access = logic::ui_script_startup_init_ui_globals_and_screens::Access;
using Outcome = logic::ui_script_startup_init_ui_globals_and_screens::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_UI_GLOBALS_AND_SCREENS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_UI_GLOBALS_AND_SCREENS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init UI globals and screens"}; return v; }

inline constexpr std::uint32_t sites[]{0x1976d7u, 0x1976dcu, 0x1976e3u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pause_flag_a_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t allocate_flags_block() {
        this->push(0x1976cfu, logic::kUiFlagsBlockSizeBytes);
        this->gp[eax] = this->pop(0x1976d1u);
        this->call(0x1976d2u, 0x1976d7u, logic::kAllocPoolTarget,
                   [&](State &v) { route(v, logic::kAllocPoolTarget, 0x1976d2u, false); });
        return this->gp[eax];
    }

    void call_init_subsystems_and_tail() {
        this->call(0x1976eau, 0x1976efu, logic::kInitDialogStateTarget,
                   [&](State &v) { route(v, logic::kInitDialogStateTarget, 0x1976eau, false); });
        this->call(0x1976efu, 0x1976f4u, logic::kInitToastBufferTarget,
                   [&](State &v) { route(v, logic::kInitToastBufferTarget, 0x1976efu, false); });
        this->call(0x1976f4u, 0x1976f9u, logic::kInitAlertBufferTarget,
                   [&](State &v) { route(v, logic::kInitAlertBufferTarget, 0x1976f4u, false); });
        this->at(0x1976f9u);
        this->enter(logic::kInitUiScreenGlobalsTarget,
                    [&](State &v) { route(v, logic::kInitUiScreenGlobalsTarget, 0x1976f9u, true); });
        this->publish(0x1976f9u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_ui_globals_and_screens::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1976cfu, 0x1976f9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_ui_globals_and_screens_detail
