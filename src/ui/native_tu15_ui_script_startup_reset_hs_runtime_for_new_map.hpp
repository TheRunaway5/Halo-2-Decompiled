#pragma once
// Boundary adapter for HS runtime new-map reset & startup script spawn, 211360
// (native_tu15_ui_script_startup_reset_hs_runtime_for_new_map_systems.hpp).
// ABI: void -> resets HS thread/global tables, evaluates scenario globals, spawns startup scripts, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_hs_runtime_for_new_map_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_hs_runtime_for_new_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_hs_runtime_for_new_map;
using Access = logic::ui_script_startup_reset_hs_runtime_for_new_map::Access;
using Outcome = logic::ui_script_startup_reset_hs_runtime_for_new_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_HS_RUNTIME_FOR_NEW_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_HS_RUNTIME_FOR_NEW_MAP"); return v; }
enum Branch : unsigned { no_scenario, skipped_game_mode, empty_globals_and_scripts, globals_low_and_scripts, globals_high_bit_and_refcount, branch_count };
static_assert(unsigned(Outcome::globals_high_bit_and_refcount) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset HS runtime for new map"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x211365u, 0x211370u, 0x211378u, 0x211383u, 0x211389u, 0x211394u, 0x21139au,
    0x2113a5u, 0x2113adu, 0x2113b6u, 0x2113bcu, 0x2113bfu, 0x2113d9u, 0x2113ddu,
    0x2113e7u, 0x2113edu, 0x2113f3u, 0x211400u, 0x211405u, 0x21140bu, 0x211432u,
    0x211435u, 0x211438u, 0x211444u, 0x21144bu, 0x211454u, 0x21145fu, 0x21146au,
    0x21146fu, 0x211475u, 0x21149au, 0x21149du, 0x2114aeu, 0x2114b3u, 0x2114b6u,
    0x2114b6u, 0x2114c0u, 0x2114c6u, 0x2114d1u, 0x2114d5u, 0x2114d9u, 0x2114e5u,
    0x2114e9u, 0x2114f3u, 0x2114f9u, 0x211504u, 0x211512u, 0x21151au, 0x211538u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::script_count_step_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::threads_ptr_r: this->gp[esi] = v; break;
        case Access::scenario_idx_r:
        case Access::game_options_ptr_r:
        case Access::global_count_r:
        case Access::globals_data_r:
        case Access::globals_data_ref_r:
        case Access::script_globals_data_r:
        case Access::local_goff_step_r: this->gp[ecx] = v; break;
        case Access::scenario_ptr_r:
        case Access::global_entries_r: this->gp[ebp] = v; break;
        case Access::threads_ptr2_r:
        case Access::thread_frame_r:
        case Access::local_scenario_step_r:
        case Access::threads_ptr_free_r: this->gp[edx] = v; break;
        case Access::threads_data_r:
        case Access::local_gidx_reload_r:
        case Access::local_thread_id_r:
        case Access::local_gidx_post_r:
        case Access::local_gidx_skip_r: this->gp[edi] = v; break;
        case Access::globals_ptr_r:
        case Access::globals_ptr_post_r:
        case Access::globals_ptr_skip_r: this->gp[ebx] = v; break;
        case Access::scenario_ptr_loop_r:
        case Access::global_init_expr_r:
        case Access::global_val_r:
        case Access::script_globals_ptr_r:
        case Access::global_count_step_r:
        case Access::local_thread_id_end_r:
        case Access::script_count_r:
        case Access::script_entries_r:
        case Access::script_count_step_r: this->gp[eax] = v; break;
        case Access::script_type_r: this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->at(0x211360u);
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kLocalFrameBytes, 4);
        this->push(0x211363u, this->gp[ebx]);
        this->push(0x211364u, this->gp[esi]);
    }

    std::uint32_t stack_ptr() const { return this->gp[esp]; }

    void set_one_ebx() {
        this->at(0x21136bu);
        this->gp[ebx] = 1u;
    }

    void call_clear_threads() {
        this->call(0x211373u, 0x211378u, logic::kClearDatumArrayTarget,
                   [&](State &v) { route(v, logic::kClearDatumArrayTarget, 0x211373u, false); });
    }

    bool compare_scenario_valid(std::uint32_t scen_idx) {
        this->at(0x21137eu);
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::kInvalidDatum, 4);
        this->at(0x211381u);
        this->flags.minus(scen_idx, this->gp[eax], 4);
        return !this->flags.zf;
    }

    bool compare_mode_is_four(std::uint32_t mode) {
        this->flags.minus(mode & 0xffu, 4u, 1);
        this->at(0x21139eu);
        return this->flags.zf;
    }

    void push_ebp() { this->push(0x2113a4u, this->gp[ebp]); }

    void push_edi_and_arg() {
        this->push(0x2113abu, this->gp[edi]);
        this->push(0x2113acu, this->gp[ebx]);
    }

    std::uint32_t call_spawn_eval_thread() {
        this->call(0x2113b1u, 0x2113b6u, logic::kSpawnThreadTarget,
                   [&](State &v) { route(v, logic::kSpawnThreadTarget, 0x2113b1u, false); });
        return this->gp[eax];
    }

    std::uint32_t compute_thread_slot(std::uint32_t tid, std::uint32_t threads_data) {
        this->at(0x2113c5u);
        this->gp[esi] = tid;
        this->at(0x2113c7u);
        this->gp[esi] = this->flags.logic(this->gp[esi] & 0xffffu, 4);
        this->at(0x2113cdu);
        this->gp[esi] = this->flags.product(this->gp[esi], logic::kThreadStrideBytes);
        this->at(0x2113d3u);
        this->gp[esi] = this->flags.plus(this->gp[esi], threads_data, 4);
        return this->gp[esi];
    }

    bool compare_count_positive(std::uint32_t gcount) {
        this->at(0x2113d5u);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->at(0x2113d7u);
        this->flags.minus(gcount, this->gp[edi], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    std::uint32_t add_global_entry(std::uint32_t entries, std::uint32_t goff) {
        this->gp[ebp] = this->flags.plus(entries, goff, 4);
        return this->gp[ebp];
    }

    bool adjust_global_slot_index(std::uint32_t gidx) {
        this->at(0x21140fu);
        this->flags.logic(gidx & 0x8000u, 4);
        this->at(0x211415u);
        if (!this->flags.zf) {
            this->at(0x211417u);
            this->gp[edi] = this->flags.logic(gidx & 0x7fffu, 4);
            return true;
        }
        this->at(0x21141fu);
        this->gp[edi] = this->flags.logic(gidx & 0x7fffu, 4);
        this->at(0x211425u);
        this->gp[edi] = this->flags.plus(this->gp[edi], logic::kBuiltinGlobalsOffset, 4);
        return false;
    }

    std::uint32_t call_claim_global(std::uint32_t globals) {
        this->at(0x21142bu);
        this->gp[edx] = globals;
        this->call(0x21142du, 0x211432u, logic::kClaimDatumTarget,
                   [&](State &v) { route(v, logic::kClaimDatumTarget, 0x21142du, false); });
        return this->gp[eax];
    }

    std::uint32_t compute_claimed_slot(std::uint32_t gdata, std::uint32_t claimed_id) {
        this->at(0x21143cu);
        this->gp[eax] = this->flags.logic(claimed_id & 0xffffu, 4);
        this->at(0x211441u);
        this->gp[eax] = gdata + this->gp[eax] * 8u;
        return this->gp[eax];
    }

    void set_ebx_gslot_val(std::uint32_t addr) {
        this->at(0x211451u);
        this->gp[ebx] = addr;
    }

    void call_eval_init_expr(std::uint32_t expr, std::uint32_t tid) {
        this->push(0x211457u, expr);
        this->at(0x211458u);
        this->gp[edx] = tid;
        this->call(0x21145au, 0x21145fu, logic::kEvalInitExprTarget,
                   [&](State &v) { route(v, logic::kEvalInitExprTarget, 0x21145au, false); });
    }

    bool test_thread_active(std::uint32_t tstatus) {
        this->flags.logic((tstatus & 0xffu) & 1u, 1);
        this->at(0x211463u);
        return !this->flags.zf;
    }

    void call_tick_eval_thread() {
        this->call(0x211465u, 0x21146au, logic::kTickEvalThreadTarget,
                   [&](State &v) { route(v, logic::kTickEvalThreadTarget, 0x211465u, false); });
    }

    bool compare_type_is_31(std::uint32_t gtype) {
        this->flags.minus(gtype & 0xffffu, 0x1fu, 2);
        return this->flags.zf;
    }

    void call_finalize_global(std::uint32_t gidx) {
        this->at(0x211479u);
        this->at(0x21147bu);
        this->gp[eax] = gidx;
        this->call(0x21147du, 0x211482u, logic::kFinalizeGlobalTarget,
                   [&](State &v) { route(v, logic::kFinalizeGlobalTarget, 0x21147du, false); });
    }

    std::uint32_t resolve_signed_global_index(std::uint32_t gidx) {
        this->at(0x211482u);
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(gidx & 0xffffu)));
        this->at(0x211485u);
        const std::uint32_t ah = (this->gp[eax] >> 8u) & 0xffu;
        this->flags.logic(ah & ah, 1);
        this->at(0x211487u);
        if (this->flags.sf) {
            this->at(0x211489u);
            this->gp[eax] = this->flags.logic(this->gp[eax] & 0x7fffu, 4);
        } else {
            this->at(0x211490u);
            this->gp[eax] = this->flags.logic(this->gp[eax] & 0x7fffu, 4);
            this->at(0x211495u);
            this->gp[eax] = this->flags.plus(this->gp[eax], logic::kBuiltinGlobalsOffset, 4);
        }
        return this->gp[eax];
    }

    bool compare_val_not_invalid(std::uint32_t val) {
        this->at(0x2114a1u);
        this->flags.minus(val, logic::kInvalidDatum, 4);
        this->at(0x2114a4u);
        return !this->flags.zf;
    }

    std::uint32_t scale_object_list_index(std::uint32_t val) {
        this->at(0x2114a6u);
        this->gp[eax] = this->flags.logic(val & 0xffffu, 4);
        this->at(0x2114abu);
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edx];
    }

    std::uint32_t inc_refcount(std::uint32_t prev_rc) {
        return this->flags.increment(prev_rc & 0xffffu, 2, false);
    }

    void set_eax_ref_entry(std::uint32_t addr) {
        this->at(0x2114bbu);
        this->gp[eax] = addr;
    }

    void call_release_eval_context(std::uint32_t gidx) {
        this->at(0x2114cau);
        this->gp[eax] = gidx;
        this->call(0x2114ccu, 0x2114d1u, logic::kReleaseEvalContextTarget,
                   [&](State &v) { route(v, logic::kReleaseEvalContextTarget, 0x2114ccu, false); });
    }

    bool advance_global_loop(std::uint32_t cur_goff, std::uint32_t total_g,
                             std::uint32_t &next_gidx, std::uint32_t &next_goff) {
        this->at(0x2114dfu);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->at(0x2114e0u);
        this->gp[ecx] = this->flags.plus(cur_goff, logic::kScriptEntryStrideBytes, 4);
        this->at(0x2114e3u);
        this->flags.minus(this->gp[edi], total_g, 4);
        next_gidx = this->gp[edi];
        next_goff = this->gp[ecx];
        return this->flags.sf != this->flags.of;
    }

    void restore_ebp(std::uint32_t scen) {
        this->at(0x2114f7u);
        this->gp[ebp] = scen;
    }

    void call_free_eval_thread() {
        this->call(0x2114ffu, 0x211504u, logic::kFreeDatumTarget,
                   [&](State &v) { route(v, logic::kFreeDatumTarget, 0x2114ffu, false); });
    }

    bool begin_script_loop(std::uint32_t scount) {
        this->at(0x21150au);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->at(0x21150cu);
        this->flags.logic(scount & scount, 4);
        this->at(0x21150eu);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return false;
        this->at(0x211510u);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        return true;
    }

    std::uint32_t add_script_entry(std::uint32_t entries, std::uint32_t soff) {
        this->at(0x211518u);
        this->gp[eax] = this->flags.plus(entries, soff, 4);
        return this->gp[eax];
    }

    bool is_auto_start_script(std::uint32_t stype) {
        const std::uint32_t w = stype & 0xffffu;
        this->at(0x21151eu);
        this->flags.logic(w & w, 2);
        this->at(0x211521u);
        if (this->flags.zf) return true;
        this->at(0x211523u);
        this->flags.minus(w, 1u, 2);
        this->at(0x211527u);
        if (this->flags.zf) return true;
        this->at(0x211529u);
        this->flags.minus(w, 2u, 2);
        this->at(0x21152du);
        return this->flags.zf;
    }

    void call_spawn_script_thread(std::uint32_t sidx) {
        this->push(0x21152fu, 0u);
        this->at(0x211531u);
        this->gp[eax] = sidx;
        this->call(0x211533u, 0x211538u, logic::kSpawnThreadTarget,
                   [&](State &v) { route(v, logic::kSpawnThreadTarget, 0x211533u, false); });
    }

    bool advance_script_loop(std::uint32_t total_s, std::uint32_t &sidx, std::uint32_t &soff) {
        this->at(0x21153eu);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->at(0x21153fu);
        this->gp[edi] = this->flags.plus(this->gp[edi], logic::kScriptEntryStrideBytes, 4);
        this->at(0x211542u);
        this->flags.minus(this->gp[esi], total_s, 4);
        sidx = this->gp[esi];
        soff = this->gp[edi];
        this->at(0x211544u);
        return this->flags.sf != this->flags.of;
    }

    void finish_full() {
        this->gp[edi] = this->pop(0x211546u);
        this->gp[ebp] = this->pop(0x211547u);
        finish_early();
    }

    void finish_early() {
        this->gp[esi] = this->pop(0x211548u);
        this->gp[ebx] = this->pop(0x211549u);
        this->at(0x21154au);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kLocalFrameBytes, 4);
        this->ret(0x21154du, 0u);
        this->publish(0x21154du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_hs_runtime_for_new_map::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x211360u, 0x21154du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_hs_runtime_for_new_map_detail
