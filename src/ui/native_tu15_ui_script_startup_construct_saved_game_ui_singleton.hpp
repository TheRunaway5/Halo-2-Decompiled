#pragma once
// Boundary adapter for saved-game UI singleton constructor thunk, 381390
// (native_tu15_ui_script_startup_construct_saved_game_ui_singleton_systems.hpp).
// ABI: void -> passes esi = 0x55C428 to 14A17D, RET 0.
#include "ui/native_tu15_ui_script_startup_construct_saved_game_ui_singleton_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_saved_game_ui_singleton_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_saved_game_ui_singleton;
using Access = logic::ui_script_startup_construct_saved_game_ui_singleton::Access;
using Outcome = logic::ui_script_startup_construct_saved_game_ui_singleton::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_UI_SINGLETON"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_UI_SINGLETON"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct saved game UI singleton"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x381390u; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void call_construct_context(std::uint32_t singleton_addr) {
        this->push(0x381390u, this->gp[esi]);
        this->at(0x381391u);
        this->gp[esi] = singleton_addr;
        this->call(0x381396u, 0x38139bu, logic::kConstructContextTarget,
                   [&](State &v) { route(v, logic::kConstructContextTarget, 0x381396u, false); });
    }

    void finish() {
        this->gp[esi] = this->pop(0x38139bu);
        this->ret(0x38139cu, 0u);
        this->publish(0x38139cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_saved_game_ui_singleton::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x381390u, 0x38139cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_construct_saved_game_ui_singleton_detail
