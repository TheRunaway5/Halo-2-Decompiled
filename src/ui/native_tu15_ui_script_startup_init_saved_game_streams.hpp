#pragma once
// Boundary adapter for saved-game file streams table initializer, 19E0AB
// (native_tu15_ui_script_startup_init_saved_game_streams_systems.hpp).
// ABI: void -> passes edi = 0x56D370 to 25D841, RET 0.
#include "ui/native_tu15_ui_script_startup_init_saved_game_streams_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_saved_game_streams_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_saved_game_streams;
using Access = logic::ui_script_startup_init_saved_game_streams::Access;
using Outcome = logic::ui_script_startup_init_saved_game_streams::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_SAVED_GAME_STREAMS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_SAVED_GAME_STREAMS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init saved game streams"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x19e0abu; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void call_init_file_streams(std::uint32_t table_addr) {
        this->push(0x19e0abu, this->gp[edi]);
        this->at(0x19e0acu);
        this->gp[edi] = table_addr;
        this->call(0x19e0b1u, 0x19e0b6u, logic::kInitFileStreamsTarget,
                   [&](State &v) { route(v, logic::kInitFileStreamsTarget, 0x19e0b1u, false); });
    }

    void finish() {
        this->gp[edi] = this->pop(0x19e0b6u);
        this->ret(0x19e0b7u, 0u);
        this->publish(0x19e0b7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_saved_game_streams::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x19e0abu, 0x19e0b7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_saved_game_streams_detail
