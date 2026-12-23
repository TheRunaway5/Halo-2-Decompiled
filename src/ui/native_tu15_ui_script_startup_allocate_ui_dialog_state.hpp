#pragma once
// Boundary adapter for UI dialog state buffer allocation, 25A71C
// (native_tu15_ui_script_startup_allocate_ui_dialog_state_systems.hpp).
// ABI: void -> allocates 0x13A8 via 126850 and stores at [0x50EECC], RET 0.
#include "ui/native_tu15_ui_script_startup_allocate_ui_dialog_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_allocate_ui_dialog_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_allocate_ui_dialog_state;
using Access = logic::ui_script_startup_allocate_ui_dialog_state::Access;
using Outcome = logic::ui_script_startup_allocate_ui_dialog_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_ALLOCATE_UI_DIALOG_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_ALLOCATE_UI_DIALOG_STATE"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup allocate UI dialog state"}; return v; }

inline constexpr std::uint32_t sites[]{0x25a726u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_ptr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t allocate_state(std::uint32_t size) {
        this->at(0x25a71cu);
        this->gp[eax] = size;
        this->call(0x25a721u, 0x25a726u, logic::kAllocPoolTarget,
                   [&](State &v) { route(v, logic::kAllocPoolTarget, 0x25a721u, false); });
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x25a72bu, 0u);
        this->publish(0x25a72bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_allocate_ui_dialog_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x25a71cu, 0x25a72bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_allocate_ui_dialog_state_detail
