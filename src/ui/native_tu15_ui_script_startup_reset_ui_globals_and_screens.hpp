#pragma once
// Boundary adapter for UI globals & buffers reset for new map, 1976FE
// (native_tu15_ui_script_startup_reset_ui_globals_and_screens_systems.hpp).
// ABI: void -> resets UI flags/dialog/toast/alert buffers, resolves tag 6, tail-calls 13BC32.
#include "ui/native_tu15_ui_script_startup_reset_ui_globals_and_screens_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_ui_globals_and_screens_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_ui_globals_and_screens;
using Access = logic::ui_script_startup_reset_ui_globals_and_screens::Access;
using Outcome = logic::ui_script_startup_reset_ui_globals_and_screens::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_UI_GLOBALS_AND_SCREENS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_UI_GLOBALS_AND_SCREENS"); return v; }
enum Branch : unsigned { pause_zero_forward, pause_nonzero_forward, pause_zero_backward, pause_nonzero_backward, branch_count };
static_assert(unsigned(Outcome::pause_nonzero_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset UI globals and screens"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1976feu, 0x197707u, 0x197710u, 0x197712u, 0x197716u, 0x197718u, 0x19771cu, 0x197729u,
    0x19772fu, 0x19773du, 0x197741u, 0x19774du, 0x19774fu, 0x19775bu, 0x19775du, 0x19776au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::alert_zero_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::flags_ptr_r:
        case Access::tag_instances_ptr_r: this->gp[ecx] = v; break;
        case Access::dialog_ptr_r:
        case Access::toast_ptr_r:
        case Access::alert_ptr_r: this->gp[edi] = v; break;
        case Access::tag_data_ptr_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->push(0x197704u, this->gp[edi]);
        this->at(0x197705u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool compare_pause_zero(std::uint32_t pause_byte) {
        this->flags.minus(pause_byte & 0xffu, 0u, 1);
        return this->flags.zf;
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t set_edi_return(std::uint32_t dst) {
        this->at(0x19770eu);
        this->gp[edi] = dst;
        return dst;
    }

    void set_edi(std::uint32_t dst) { this->gp[edi] = dst; }

    std::uint32_t materialize_enabled_byte() {
        this->at(0x197713u);
        const std::uint32_t bit = this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | bit;
        return bit;
    }

    std::uint32_t call_resolve_ui_tag() {
        this->at(0x197720u);
        this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | logic::kUiGlobalsTagIndex;
        this->call(0x197724u, 0x197729u, logic::kResolveGlobalUiTagTarget,
                   [&](State &v) { route(v, logic::kResolveGlobalUiTagTarget, 0x197724u, false); });
        return this->gp[eax];
    }

    std::uint32_t compute_tag_slot_offset(std::uint32_t datum) {
        this->at(0x197735u);
        this->gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        this->at(0x19773au);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }

    void prepare_dialog_clear() {
        this->at(0x197746u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x197748u);
        this->gp[ecx] = logic::kDialogClearDwords;
    }

    void prepare_toast_fill() {
        this->push(0x197755u, logic::kToastClearDwords);
        this->gp[ecx] = this->pop(0x197757u);
        this->at(0x197758u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
    }

    void prepare_alert_clear() {
        this->at(0x197763u);
        this->gp[ecx] = logic::kAlertClearDwords;
        this->at(0x197768u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void step_rep_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void tail_call_reset_screen_state() {
        this->gp[edi] = this->pop(0x19776cu);
        this->at(0x19776du);
        Port<State>::enter(logic::kResetUiScreenStateTarget,
                           [&](State &v) { route(v, logic::kResetUiScreenStateTarget, 0x19776du, true); });
        this->publish(0x19776du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_ui_globals_and_screens::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1976feu, 0x19776du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_ui_globals_and_screens_detail
