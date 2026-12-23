#pragma once
// Boundary adapter for UI screen globals initializer, 13BC10
// (native_tu15_ui_script_startup_init_ui_screen_globals_systems.hpp).
// ABI: void -> allocates 0x1E4 screen state, clears 0x4F3220[0x20], tail-calls 13D710.
#include "ui/native_tu15_ui_script_startup_init_ui_screen_globals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_ui_screen_globals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_ui_screen_globals;
using Access = logic::ui_script_startup_init_ui_screen_globals::Access;
using Outcome = logic::ui_script_startup_init_ui_screen_globals::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_UI_SCREEN_GLOBALS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_UI_SCREEN_GLOBALS"); return v; }
enum Branch : unsigned { initialized_forward, initialized_backward, branch_count };
static_assert(unsigned(Outcome::initialized_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init UI screen globals"}; return v; }

inline constexpr std::uint32_t sites[]{0x13bc1du, 0x13bc2au};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_table_zero_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() { this->push(0x13bc10u, this->gp[edi]); }

    std::uint32_t allocate_screen_state() {
        this->at(0x13bc11u);
        this->gp[eax] = logic::kScreenStateBytes;
        this->call(0x13bc16u, 0x13bc1bu, logic::kAllocRuntimePoolTarget,
                   [&](State &v) { route(v, logic::kAllocRuntimePoolTarget, 0x13bc16u, false); });
        return this->gp[eax];
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }
    void push_clear_count() { this->push(0x13bc1bu, logic::kScreenSlotTableDwords); }

    void prepare_clear_loop() {
        this->gp[ecx] = this->pop(0x13bc22u);
        this->at(0x13bc23u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x13bc25u);
        this->gp[edi] = logic::kScreenSlotTableAddr;
    }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void tail_call_reset_all_slots() {
        this->gp[edi] = this->pop(0x13bc2cu);
        this->at(0x13bc2du);
        Port<State>::enter(logic::kResetAllSlotsTarget,
                           [&](State &v) { route(v, logic::kResetAllSlotsTarget, 0x13bc2du, true); });
        this->publish(0x13bc2du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_ui_screen_globals::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x13bc10u, 0x13bc2du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_ui_screen_globals_detail
