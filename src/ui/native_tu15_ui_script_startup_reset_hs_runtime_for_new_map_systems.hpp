#pragma once
// Pure native logic for HS runtime new-map reset & startup script spawn (0x00211360).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_hs_runtime_for_new_map {

inline constexpr std::uint32_t kThreadsTablePtrAddr = 0x505e5cu;
inline constexpr std::uint32_t kGlobalsTablePtrAddr = 0x505e58u;
inline constexpr std::uint32_t kScriptGlobalsDataPtrAddr = 0x5020b0u;
inline constexpr std::uint32_t kScenarioDatumIndexAddr = 0x474c20u;
inline constexpr std::uint32_t kScenarioTagPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kGameOptionsPtrAddr = 0x4f3218u;
inline constexpr std::uint32_t kHsActiveFlagAddr = 0x505e60u;
inline constexpr std::uint32_t kHsActiveThreadAddr = 0x505e64u;
inline constexpr std::uint32_t kClearDatumArrayTarget = 0x16e600u;
inline constexpr std::uint32_t kSpawnThreadTarget = 0x211a80u;
inline constexpr std::uint32_t kClaimDatumTarget = 0x16e7f0u;
inline constexpr std::uint32_t kEvalInitExprTarget = 0x211cb0u;
inline constexpr std::uint32_t kTickEvalThreadTarget = 0x211b10u;
inline constexpr std::uint32_t kFinalizeGlobalTarget = 0x2125b0u;
inline constexpr std::uint32_t kReleaseEvalContextTarget = 0x212760u;
inline constexpr std::uint32_t kFreeDatumTarget = 0x16e8a0u;
inline constexpr std::uint32_t kThreadStrideBytes = 0x418u;
inline constexpr std::uint32_t kScriptEntryStrideBytes = 0x28u;
inline constexpr std::uint32_t kBuiltinGlobalsOffset = 0x41du;
inline constexpr std::uint32_t kLocalFrameBytes = 0x10u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct HsRuntimeDatumHeader {
    std::uint8_t prefix[0x29];
    std::uint8_t valid_flag;
    std::uint8_t pad[0x1a];
    std::uint32_t data_ptr;
};
static_assert(offsetof(HsRuntimeDatumHeader, valid_flag) == 0x29u);
static_assert(offsetof(HsRuntimeDatumHeader, data_ptr) == 0x44u);

struct HsScenarioHeader {
    std::uint8_t prefix[0x1b8];
    std::uint32_t script_count;
    std::uint32_t script_entries_ptr;
    std::uint32_t global_count;
    std::uint32_t global_entries_ptr;
};
static_assert(offsetof(HsScenarioHeader, script_count) == 0x1b8u);
static_assert(offsetof(HsScenarioHeader, script_entries_ptr) == 0x1bcu);
static_assert(offsetof(HsScenarioHeader, global_count) == 0x1c0u);
static_assert(offsetof(HsScenarioHeader, global_entries_ptr) == 0x1c4u);

struct HsThreadSlot {
    std::uint8_t pad_00[3];
    std::uint8_t status_flags;
    std::uint32_t sleep_until;
    std::uint8_t pad_08[8];
    std::uint32_t stack_frame_ptr;
};
static_assert(offsetof(HsThreadSlot, status_flags) == 0x3u);
static_assert(offsetof(HsThreadSlot, sleep_until) == 0x4u);
static_assert(offsetof(HsThreadSlot, stack_frame_ptr) == 0x10u);

namespace ui_script_startup_reset_hs_runtime_for_new_map {

enum class Access : unsigned {
    threads_ptr_r,
    threads_valid_w,
    scenario_idx_r,
    active_flag_w,
    active_thread_w,
    game_options_ptr_r,
    game_mode_r,
    scenario_ptr_r,
    local_scenario_w,
    threads_ptr2_r,
    threads_data_r,
    global_count_r,
    local_thread_id_w,
    local_gidx_w,
    globals_ptr_r,
    local_goff_w,
    local_gidx_reload_r,
    scenario_ptr_loop_r,
    global_entries_r,
    local_goff_add_r,
    globals_data_r,
    thread_frame_r,
    local_thread_id_r,
    thread_sleep_w,
    frame_depth_w,
    global_init_expr_r,
    thread_status_r,
    global_type_r,
    globals_ptr_post_r,
    local_gidx_post_r,
    globals_data_ref_r,
    global_val_r,
    script_globals_ptr_r,
    script_globals_data_r,
    refcount_r,
    refcount_w,
    globals_ptr_skip_r,
    local_gidx_skip_r,
    local_goff_step_r,
    local_scenario_step_r,
    global_count_step_r,
    local_gidx_next_w,
    local_goff_next_w,
    local_thread_id_end_r,
    threads_ptr_free_r,
    script_count_r,
    script_entries_r,
    script_type_r,
    script_count_step_r,
};

enum class Outcome : unsigned {
    no_scenario,
    skipped_game_mode,
    empty_globals_and_scripts,
    globals_low_and_scripts,
    globals_high_bit_and_refcount,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter();
    const std::uint32_t threads = memory.load32(Access::threads_ptr_r, kThreadsTablePtrAddr);
    control.set_one_ebx();
    memory.store8(Access::threads_valid_w, threads + std::uint32_t(offsetof(HsRuntimeDatumHeader, valid_flag)), 1u);
    control.call_clear_threads();

    const std::uint32_t scen_idx = memory.load32(Access::scenario_idx_r, kScenarioDatumIndexAddr);
    const bool has_scenario = control.compare_scenario_valid(scen_idx);
    memory.store8(Access::active_flag_w, kHsActiveFlagAddr, 1u);
    memory.store32(Access::active_thread_w, kHsActiveThreadAddr, kInvalidDatum);
    if (!has_scenario) {
        control.finish_early();
        return Outcome::no_scenario;
    }

    const std::uint32_t opts = memory.load32(Access::game_options_ptr_r, kGameOptionsPtrAddr);
    const std::uint32_t mode = memory.load8(Access::game_mode_r, opts + 0xcu);
    if (control.compare_mode_is_four(mode)) {
        control.finish_early();
        return Outcome::skipped_game_mode;
    }

    control.push_ebp();
    const std::uint32_t scenario = memory.load32(Access::scenario_ptr_r, kScenarioTagPtrAddr);
    control.push_edi_and_arg();
    memory.store32(Access::local_scenario_w, control.stack_ptr() + 0x20u, scenario);
    const std::uint32_t eval_thread_id = control.call_spawn_eval_thread();

    const std::uint32_t threads2 = memory.load32(Access::threads_ptr2_r, kThreadsTablePtrAddr);
    const std::uint32_t threads_data = memory.load32(
        Access::threads_data_r, threads2 + std::uint32_t(offsetof(HsRuntimeDatumHeader, data_ptr)));
    const std::uint32_t gcount = memory.load32(
        Access::global_count_r, scenario + std::uint32_t(offsetof(HsScenarioHeader, global_count)));
    const std::uint32_t thread_slot = control.compute_thread_slot(eval_thread_id, threads_data);
    const bool has_globals = control.compare_count_positive(gcount);
    memory.store32(Access::local_thread_id_w, control.stack_ptr() + 0x18u, eval_thread_id);
    memory.store32(Access::local_gidx_w, control.stack_ptr() + 0x10u, 0u);

    bool saw_high_bit = false;
    bool saw_refcount = false;
    bool did_globals = false;
    std::uint32_t scenario_cur = scenario;

    if (has_globals) {
        did_globals = true;
        std::uint32_t globals = memory.load32(Access::globals_ptr_r, kGlobalsTablePtrAddr);
        memory.store32(Access::local_goff_w, control.stack_ptr() + 0x14u, 0u);
        std::uint32_t gidx = 0u;
        bool first_iter = true;
        for (;;) {
            if (!first_iter) {
                gidx = memory.load32(Access::local_gidx_reload_r, control.stack_ptr() + 0x10u);
            }
            first_iter = false;
            const std::uint32_t scen_loop = memory.load32(Access::scenario_ptr_loop_r, kScenarioTagPtrAddr);
            const std::uint32_t gentries = memory.load32(
                Access::global_entries_r, scen_loop + std::uint32_t(offsetof(HsScenarioHeader, global_entries_ptr)));
            const std::uint32_t goff = memory.load32(Access::local_goff_add_r, control.stack_ptr() + 0x14u);
            const std::uint32_t gentry = control.add_global_entry(gentries, goff);
            if (control.adjust_global_slot_index(gidx)) {
                saw_high_bit = true;
            }
            const std::uint32_t claimed_id = control.call_claim_global(globals);
            const std::uint32_t gdata = memory.load32(
                Access::globals_data_r, globals + std::uint32_t(offsetof(HsRuntimeDatumHeader, data_ptr)));
            const std::uint32_t tframe = memory.load32(
                Access::thread_frame_r, thread_slot + std::uint32_t(offsetof(HsThreadSlot, stack_frame_ptr)));
            const std::uint32_t tid = memory.load32(Access::local_thread_id_r, control.stack_ptr() + 0x18u);
            const std::uint32_t gslot = control.compute_claimed_slot(gdata, claimed_id);
            memory.store32(Access::thread_sleep_w, thread_slot + std::uint32_t(offsetof(HsThreadSlot, sleep_until)), kInvalidDatum);
            memory.store16(Access::frame_depth_w, tframe + 0xcu, 0u);
            control.set_ebx_gslot_val(gslot + 4u);
            const std::uint32_t init_expr = memory.load32(Access::global_init_expr_r, gentry + 0x24u);
            control.call_eval_init_expr(init_expr, tid);

            const std::uint32_t tstatus = memory.load8(
                Access::thread_status_r, thread_slot + std::uint32_t(offsetof(HsThreadSlot, status_flags)));
            if (control.test_thread_active(tstatus)) {
                control.call_tick_eval_thread();
                const std::uint32_t gtype = memory.load16(Access::global_type_r, gentry + 0x20u);
                const bool is_object_list = control.compare_type_is_31(gtype);
                globals = memory.load32(Access::globals_ptr_post_r, kGlobalsTablePtrAddr);
                gidx = memory.load32(Access::local_gidx_post_r, control.stack_ptr() + 0x10u);
                if (is_object_list) {
                    control.call_finalize_global(gidx);
                    const std::uint32_t resolved_idx = control.resolve_signed_global_index(gidx);
                    const std::uint32_t gdata_ref = memory.load32(
                        Access::globals_data_ref_r, globals + std::uint32_t(offsetof(HsRuntimeDatumHeader, data_ptr)));
                    const std::uint32_t gval = memory.load32(Access::global_val_r, gdata_ref + resolved_idx * 8u + 4u);
                    if (control.compare_val_not_invalid(gval)) {
                        saw_refcount = true;
                        const std::uint32_t list_off = control.scale_object_list_index(gval);
                        const std::uint32_t sg_table = memory.load32(Access::script_globals_ptr_r, kScriptGlobalsDataPtrAddr);
                        const std::uint32_t sg_data = memory.load32(
                            Access::script_globals_data_r, sg_table + std::uint32_t(offsetof(HsRuntimeDatumHeader, data_ptr)));
                        const std::uint32_t ref_addr = sg_data + list_off * 4u + 4u;
                        const std::uint32_t prev_rc = memory.load16(Access::refcount_r, ref_addr);
                        memory.store16(Access::refcount_w, ref_addr, control.inc_refcount(prev_rc));
                        control.set_eax_ref_entry(sg_data + list_off * 4u);
                    }
                }
            } else {
                globals = memory.load32(Access::globals_ptr_skip_r, kGlobalsTablePtrAddr);
                gidx = memory.load32(Access::local_gidx_skip_r, control.stack_ptr() + 0x10u);
            }

            control.call_release_eval_context(gidx);
            const std::uint32_t cur_goff = memory.load32(Access::local_goff_step_r, control.stack_ptr() + 0x14u);
            scenario_cur = memory.load32(Access::local_scenario_step_r, control.stack_ptr() + 0x1cu);
            const std::uint32_t total_g = memory.load32(
                Access::global_count_step_r, scenario_cur + std::uint32_t(offsetof(HsScenarioHeader, global_count)));
            std::uint32_t next_gidx = 0u;
            std::uint32_t next_goff = 0u;
            const bool more = control.advance_global_loop(cur_goff, total_g, next_gidx, next_goff);
            memory.store32(Access::local_gidx_next_w, control.stack_ptr() + 0x10u, next_gidx);
            memory.store32(Access::local_goff_next_w, control.stack_ptr() + 0x14u, next_goff);
            if (!more) break;
        }
        (void)memory.load32(Access::local_thread_id_end_r, control.stack_ptr() + 0x18u);
        control.restore_ebp(scenario_cur);
    }

    (void)memory.load32(Access::threads_ptr_free_r, kThreadsTablePtrAddr);
    control.call_free_eval_thread();

    const std::uint32_t scount = memory.load32(
        Access::script_count_r, scenario_cur + std::uint32_t(offsetof(HsScenarioHeader, script_count)));
    bool did_scripts = false;
    if (control.begin_script_loop(scount)) {
        did_scripts = true;
        std::uint32_t sidx = 0u;
        std::uint32_t soff = 0u;
        for (;;) {
            const std::uint32_t sentries = memory.load32(
                Access::script_entries_r, scenario_cur + std::uint32_t(offsetof(HsScenarioHeader, script_entries_ptr)));
            const std::uint32_t sentry = control.add_script_entry(sentries, soff);
            const std::uint32_t stype = memory.load16(Access::script_type_r, sentry + 0x20u);
            if (control.is_auto_start_script(stype)) {
                control.call_spawn_script_thread(sidx);
            }
            const std::uint32_t total_s = memory.load32(
                Access::script_count_step_r, scenario_cur + std::uint32_t(offsetof(HsScenarioHeader, script_count)));
            if (!control.advance_script_loop(total_s, sidx, soff)) break;
        }
    }
    control.finish_full();
    if (saw_high_bit && saw_refcount) return Outcome::globals_high_bit_and_refcount;
    if (did_globals || did_scripts) return Outcome::globals_low_and_scripts;
    return Outcome::empty_globals_and_scripts;
}

} // namespace ui_script_startup_reset_hs_runtime_for_new_map
} // namespace halo2::native_ui_script_startup_reset_hs_runtime_for_new_map
