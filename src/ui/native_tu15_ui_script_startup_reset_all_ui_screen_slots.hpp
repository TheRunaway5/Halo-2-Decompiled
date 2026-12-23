#pragma once
// Boundary adapter for resetting all 4 UI screen slots, 13D710
// (native_tu15_ui_script_startup_reset_all_ui_screen_slots_systems.hpp).
// ABI: void -> calls 13D722(edx = 0..3), RET 0.
#include "ui/native_tu15_ui_script_startup_reset_all_ui_screen_slots_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_all_ui_screen_slots_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_all_ui_screen_slots;
using Access = logic::ui_script_startup_reset_all_ui_screen_slots::Access;
using Outcome = logic::ui_script_startup_reset_all_ui_screen_slots::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_ALL_UI_SCREEN_SLOTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_ALL_UI_SCREEN_SLOTS"); return v; }
enum Branch : unsigned { reset_all, branch_count };
static_assert(unsigned(Outcome::reset_all) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset all UI screen slots"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x13d710u; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void begin_loop() {
        this->push(0x13d710u, this->gp[esi]);
        this->at(0x13d711u);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }

    void call_reset_slot() {
        this->at(0x13d713u);
        this->gp[edx] = this->gp[esi];
        this->call(0x13d715u, 0x13d71au, logic::kResetSlotTarget,
                   [&](State &v) { route(v, logic::kResetSlotTarget, 0x13d715u, false); });
    }

    bool next_slot_and_continue() {
        this->at(0x13d71au);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->at(0x13d71bu);
        this->flags.minus(this->gp[esi], logic::kScreenSlotCount, 4);
        this->at(0x13d71eu);
        return this->flags.sf != this->flags.of;
    }

    void finish() {
        this->gp[esi] = this->pop(0x13d720u);
        this->ret(0x13d721u, 0u);
        this->publish(0x13d721u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_all_ui_screen_slots::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x13d710u, 0x13d721u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_all_ui_screen_slots_detail
