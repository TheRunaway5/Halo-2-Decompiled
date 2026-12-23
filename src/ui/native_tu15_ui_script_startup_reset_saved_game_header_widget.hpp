#pragma once
// Boundary adapter for saved-game header widget reset, 23B670
// (native_tu15_ui_script_startup_reset_saved_game_header_widget_systems.hpp).
// ABI: ecx = widget -> clears payload, sets status=-1, tail-calls 23B844.
#include "ui/native_tu15_ui_script_startup_reset_saved_game_header_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_saved_game_header_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_saved_game_header_widget;
using Access = logic::ui_script_startup_reset_saved_game_header_widget::Access;
using Outcome = logic::ui_script_startup_reset_saved_game_header_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_HEADER_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_HEADER_WIDGET"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset saved game header widget"}; return v; }

inline constexpr std::uint32_t sites[]{0x23b67bu, 0x23b67du, 0x23b67du};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::status_flags_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_prepare() {
        this->push(0x23b670u, this->gp[edi]);
        this->at(0x23b671u);
        this->gp[edx] = this->gp[ecx];
        this->push(0x23b673u, logic::kPayloadDwordCount);
        this->gp[ecx] = this->pop(0x23b675u);
        this->at(0x23b676u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x23b678u);
        this->gp[edi] = this->gp[edx] + std::uint32_t(offsetof(logic::SavedGameHeaderResetView, payload));
        return this->gp[edx];
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t or_invalid(std::uint32_t prev) {
        return this->flags.logic(prev | logic::kInvalidFlag, 4);
    }

    void tail_call_reset_base(std::uint32_t widget) {
        this->at(0x23b681u);
        this->gp[ecx] = widget;
        this->gp[edi] = this->pop(0x23b683u);
        this->at(0x23b684u);
        this->enter(logic::kResetBaseWidgetTarget,
                    [&](State &v) { route(v, logic::kResetBaseWidgetTarget, 0x23b684u, true); });
        this->publish(0x23b684u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_saved_game_header_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x23b670u, 0x23b684u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_saved_game_header_widget_detail
