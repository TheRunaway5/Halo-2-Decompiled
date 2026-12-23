#pragma once
// Boundary adapter for HS scripting subsystem reset for new map, 212A20
// (native_tu15_ui_script_startup_reset_hs_scripting_system_systems.hpp).
// ABI: void -> binds/compiles scenario syntax, clears globals tables, tail-calls 211360.
#include "ui/native_tu15_ui_script_startup_reset_hs_scripting_system_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_hs_scripting_system_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_hs_scripting_system;
using Access = logic::ui_script_startup_reset_hs_scripting_system::Access;
using Outcome = logic::ui_script_startup_reset_hs_scripting_system::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_HS_SCRIPTING_SYSTEM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_HS_SCRIPTING_SYSTEM"); return v; }
enum Branch : unsigned { no_active_scenario, copied_and_skipped_compile, copied_and_compiled_scripts, unbacked_and_compiled_source_nonpos, branch_count };
static_assert(unsigned(Outcome::unbacked_and_compiled_source_nonpos) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset HS scripting system"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x212a21u, 0x212a30u, 0x212a3bu, 0x212a41u, 0x212a47u, 0x212a4du,
    0x212a58u, 0x212a62u, 0x212a71u, 0x212a77u, 0x212a80u, 0x212a86u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_valid_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::scenario_idx_r:
        case Access::syntax_ptr_r:
        case Access::globals_table_ptr_r:
        case Access::secondary_table_ptr_r: this->gp[esi] = v; break;
        case Access::scenario_ptr_r: this->gp[edi] = v; break;
        case Access::syntax_data_ptr_r: this->gp[ecx] = v; break;
        case Access::syntax_data_size_r:
        case Access::script_count_r:
        case Access::source_file_count_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() { this->push(0x212a20u, this->gp[esi]); }

    void prepare_scenario_check(std::uint32_t scen_idx) {
        this->at(0x212a27u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x212a29u);
        this->flags.minus(scen_idx, 0xffffffffu, 4);
        this->at(0x212a2cu);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (this->flags.zf ? 1u : 0u);
        this->push(0x212a2fu, this->gp[edi]);
    }

    bool has_scenario_and_ptr(std::uint32_t scen) {
        this->at(0x212a36u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->at(0x212a37u);
        this->flags.logic(scen & this->gp[eax], 4);
        this->at(0x212a39u);
        return !this->flags.zf;
    }

    bool test_external_backed(std::uint32_t sflags) {
        this->flags.logic((sflags & 0xffu) & logic::kExternalBackedFlagBit, 1);
        this->at(0x212a45u);
        return !this->flags.zf;
    }

    void call_copy_external_data() {
        this->call(0x212a53u, 0x212a58u, logic::kCopyExternalDataTarget,
                   [&](State &v) { route(v, logic::kCopyExternalDataTarget, 0x212a53u, false); });
    }

    bool test_scripts_nonzero(std::uint32_t scount) {
        this->at(0x212a5eu);
        this->flags.logic(scount & scount, 4);
        this->at(0x212a60u);
        return !this->flags.zf;
    }

    bool test_source_files_positive(std::uint32_t fcount) {
        this->at(0x212a68u);
        this->flags.logic(fcount & fcount, 4);
        this->at(0x212a6au);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void call_compile_syntax() {
        this->call(0x212a6cu, 0x212a71u, logic::kCompileSyntaxTreeTarget,
                   [&](State &v) { route(v, logic::kCompileSyntaxTreeTarget, 0x212a6cu, false); });
    }

    void call_clear_globals() {
        this->call(0x212a7bu, 0x212a80u, logic::kClearDatumArrayTarget,
                   [&](State &v) { route(v, logic::kClearDatumArrayTarget, 0x212a7bu, false); });
    }

    void call_clear_secondary_and_tail_reset() {
        this->call(0x212a8au, 0x212a8fu, logic::kClearDatumArrayTarget,
                   [&](State &v) { route(v, logic::kClearDatumArrayTarget, 0x212a8au, false); });
        this->gp[edi] = this->pop(0x212a8fu);
        this->gp[esi] = this->pop(0x212a90u);
        this->at(0x212a91u);
        Port<State>::enter(logic::kResetHsRuntimeTarget,
                           [&](State &v) { route(v, logic::kResetHsRuntimeTarget, 0x212a91u, true); });
        this->publish(0x212a91u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_hs_scripting_system::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x212a20u, 0x212a91u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_hs_scripting_system_detail
