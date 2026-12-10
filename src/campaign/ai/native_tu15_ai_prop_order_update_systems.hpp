#pragma once
// Native TU1.5 AI prop order update and ending-condition evaluator (20AEA0).
// Pure systems logic: applies a forced order or evaluates/applies pending
// prop orders (via 29A9E0, 20B150, 203B60), then checks squad ending
// conditions (via 29AB30) and notifies all actors on the prop (via 20CFF0,
// 1EC820, 203B60) when the required condition threshold is met.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_order_update {

inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;
inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;

inline constexpr std::uint32_t frame_size = 0x1cu;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t squad_stride = 0x7cu;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t invalid_index16 = 0xffffu;
inline constexpr std::uint8_t flags2_order_active_bit = 0x40u;
inline constexpr std::uint8_t squad_keep_order_bit = 0x01u;
inline constexpr std::uint32_t condition_zone_bias = 0x6eu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t enabled;
};
static_assert(offsetof(AiGlobals, enabled) == 0x01u);

struct ScenarioHeader {
    std::byte pad0[0x244];
    std::uint32_t squads;
};
static_assert(offsetof(ScenarioHeader, squads) == 0x244u);

struct SquadRecord {
    std::byte pad0[0x24];
    std::uint8_t flags;
    std::byte pad25[0x37];
    std::int32_t cond_group_a_count;
    std::byte pad60[0x04];
    std::int32_t cond_group_b_count;
    std::uint32_t cond_group_b_ptr;
    std::byte pad6c[0x10];
};
static_assert(offsetof(SquadRecord, flags) == 0x24u);
static_assert(offsetof(SquadRecord, cond_group_a_count) == 0x5cu);
static_assert(offsetof(SquadRecord, cond_group_b_count) == 0x64u);
static_assert(offsetof(SquadRecord, cond_group_b_ptr) == 0x68u);
static_assert(sizeof(SquadRecord) == squad_stride);

struct ConditionSet {
    std::uint16_t rule_type;
    std::uint16_t zone_flag;
    std::int32_t condition_count;
    std::uint32_t conditions_ptr;
};
static_assert(offsetof(ConditionSet, rule_type) == 0x00u);
static_assert(offsetof(ConditionSet, zone_flag) == 0x02u);
static_assert(offsetof(ConditionSet, condition_count) == 0x04u);
static_assert(offsetof(ConditionSet, conditions_ptr) == 0x08u);

struct ConditionEntry {
    std::uint32_t flags;
    std::uint16_t expr_index;
    std::uint16_t pad6;
};
static_assert(offsetof(ConditionEntry, flags) == 0x00u);
static_assert(offsetof(ConditionEntry, expr_index) == 0x04u);
static_assert(sizeof(ConditionEntry) == 8u);

struct PropRecord {
    std::byte pad0[0x02];
    std::uint8_t flags_2;
    std::byte pad3[0x27];
    std::int16_t current_order;
    std::byte pad2c[0x34];
    std::uint8_t condition_triggered;
    std::byte pad61[0x01];
    std::int16_t pending_order;
    std::int16_t pending_timer;
    std::int16_t pending_zone;
    std::byte pad68[0x30];
};
static_assert(offsetof(PropRecord, flags_2) == 0x02u);
static_assert(offsetof(PropRecord, current_order) == 0x2au);
static_assert(offsetof(PropRecord, condition_triggered) == 0x60u);
static_assert(offsetof(PropRecord, pending_order) == 0x62u);
static_assert(offsetof(PropRecord, pending_timer) == 0x64u);
static_assert(offsetof(PropRecord, pending_zone) == 0x66u);
static_assert(sizeof(PropRecord) == prop_stride);

struct ActorRecord {
    std::byte pad0[0x20];
    std::uint32_t next_prop_actor;
    std::byte pad24[0x864];
};
static_assert(offsetof(ActorRecord, next_prop_actor) == 0x20u);
static_assert(sizeof(ActorRecord) == actor_stride);

enum class Access : unsigned {
    prop_handle_arg_load,
    props_array_load,
    props_data_load,
    forced_flags2_load,
    forced_cur_order_load,
    forced_scenario_load,
    forced_squads_load,
    forced_squad_flags_load,
    eval_flags2_load,
    eval_cur_order_load,
    eval_pending_order_load,
    local_out_zone_init_store,
    eval_pending_timer_load,
    eval_pending_zone_load,
    local_out_delay_load,
    prop_pending_timer_store,
    local_out_zone_sched_load,
    prop_pending_order_store,
    prop_pending_zone_store,
    local_out_zone_apply_load,
    s2_pending_order_load,
    s2_triggered_load,
    s2_cur_order_load,
    s2_scenario_load,
    s2_squads_load,
    local_squad_ptr_store,
    s2_group_a_cnt_load,
    s2_group_b_cnt_load,
    s2_cond_set_ptr_load,
    cond_rule_type_load,
    local_matched_init_store,
    local_req_any_store,
    cond_count_req_load,
    local_req_all_store,
    cond_count_check_load,
    local_cond_idx_init_store,
    cond_entries_ptr_load,
    cond_expr_index_load,
    prop_handle_cond_reload,
    cond_entry_flags_load,
    local_matched_inc_load,
    local_req_cmp_load,
    local_matched_inc_store,
    local_cond_idx_reload,
    cond_count_loop_load,
    local_cond_idx_store,
    cond_zone_flag_load,
    prop_handle_trigger_reload,
    prop_triggered_store,
    iter_next_actor_load,
    notify_ai_globals_load,
    notify_ai_enabled_load,
    notify_actors_array_load,
    notify_actors_data_load,
    notify_actor_next_load,
    local_squad_ptr_reload,
    count,
};

template<class Memory, class Frame>
void update_prop_order(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame_and_save_ebx_ebp();
    const std::uint32_t prop_handle = memory.load32(prop_handle_arg_load, frame.local(0x28u));
    const std::uint32_t prop_off = frame.save_esi_scale_prop_and_save_forced(prop_handle);
    const std::uint32_t props_array = memory.load32(props_array_load, ai_props_array_ptr);
    const std::uint32_t prop = frame.add_props_base_cmp_forced_and_save_edi(
        prop_off, memory.load32(props_data_load, props_array + offsetof(DataArray, data)));

    // Stage 1: Forced order application or pending/evaluated order transition.
    bool do_eval = true;
    if (frame.has_forced_order()) {
        bool do_overwrite = true;
        const std::uint32_t f2 = memory.load8(forced_flags2_load, prop + offsetof(PropRecord, flags_2));
        if (frame.forced_prop_is_active(f2)) {
            const std::uint32_t cur_ord = memory.load16(
                forced_cur_order_load, prop + offsetof(PropRecord, current_order));
            if (frame.forced_cur_order_valid(cur_ord)) {
                frame.sextend_forced_cur_order(cur_ord);
                const std::uint32_t scen = memory.load32(forced_scenario_load, scenario_ptr);
                const std::uint32_t sq_off = frame.scale_forced_squad();
                const std::uint32_t squads = memory.load32(
                    forced_squads_load, scen + offsetof(ScenarioHeader, squads));
                const std::uint32_t sq_fl = memory.load8(
                    forced_squad_flags_load, sq_off + squads + offsetof(SquadRecord, flags));
                if (frame.forced_squad_keeps_order(sq_fl)) {
                    do_overwrite = false;
                }
            }
        }
        if (do_overwrite) {
            frame.call_forced_order_apply(prop_handle);
            do_eval = false;
        }
    }

    if (do_eval) {
        const std::uint32_t f2 = memory.load8(eval_flags2_load, prop + offsetof(PropRecord, flags_2));
        if (frame.eval_prop_is_active(f2)) {
            const std::uint32_t cur_ord = memory.load16(
                eval_cur_order_load, prop + offsetof(PropRecord, current_order));
            if (frame.eval_cur_order_valid(cur_ord)) {
                frame.zero_eax();
                const std::uint32_t pend = memory.load16(
                    eval_pending_order_load, prop + offsetof(PropRecord, pending_order));
                frame.compare_pending_order(pend);
                memory.store32(local_out_zone_init_store, frame.local(0x14u), invalid_handle);

                bool apply_now = false;
                std::uint32_t next_ord = pend;
                if (!frame.pending_order_is_invalid()) {
                    const std::uint32_t timer = memory.load16(
                        eval_pending_timer_load, prop + offsetof(PropRecord, pending_timer));
                    if (frame.pending_timer_expired(timer)) {
                        (void)memory.load16(eval_pending_zone_load, prop + offsetof(PropRecord, pending_zone));
                        apply_now = true;
                    }
                } else {
                    next_ord = frame.call_evaluate_order(prop_handle);
                    if (frame.evaluated_order_valid(next_ord)) {
                        const std::uint32_t delay = memory.load16(local_out_delay_load, frame.local(0x10u));
                        if (frame.eval_delay_positive(delay)) {
                            memory.store16(prop_pending_timer_store, prop + offsetof(PropRecord, pending_timer), delay);
                            const std::uint32_t z = memory.load16(local_out_zone_sched_load, frame.local(0x14u));
                            memory.store16(
                                prop_pending_order_store, prop + offsetof(PropRecord, pending_order), next_ord);
                            memory.store16(prop_pending_zone_store, prop + offsetof(PropRecord, pending_zone), z);
                        } else {
                            (void)memory.load32(local_out_zone_apply_load, frame.local(0x14u));
                            apply_now = true;
                        }
                    }
                }

                if (apply_now && frame.apply_order_valid(next_ord)) {
                    frame.call_apply_order_and_optional_zone(prop_handle, next_ord);
                }
            }
        }
    }

    // Stage 2: Check squad ending conditions when no pending order and not yet triggered.
    const std::uint32_t pend_s2 = memory.load16(s2_pending_order_load, prop + offsetof(PropRecord, pending_order));
    if (!frame.s2_no_pending_order(pend_s2)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t triggered = memory.load8(
        s2_triggered_load, prop + offsetof(PropRecord, condition_triggered));
    if (!frame.s2_not_triggered(triggered)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t cur_s2 = memory.load16(s2_cur_order_load, prop + offsetof(PropRecord, current_order));
    if (!frame.s2_cur_order_valid(cur_s2)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t scen = memory.load32(s2_scenario_load, scenario_ptr);
    const std::uint32_t squads = memory.load32(s2_squads_load, scen + offsetof(ScenarioHeader, squads));
    const std::uint32_t squad = frame.compute_s2_squad_ptr(cur_s2, squads);
    memory.store32(local_squad_ptr_store, frame.local(0x1cu), squad);
    if (!frame.s2_squad_nonnull()) {
        frame.finish_common();
        return;
    }

    const std::uint32_t grp_a = memory.load32(
        s2_group_a_cnt_load, squad + offsetof(SquadRecord, cond_group_a_count));
    if (!frame.s2_group_a_positive(grp_a)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t grp_b = memory.load32(
        s2_group_b_cnt_load, squad + offsetof(SquadRecord, cond_group_b_count));
    if (!frame.s2_group_b_positive(grp_b)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t cond_set = memory.load32(
        s2_cond_set_ptr_load, squad + offsetof(SquadRecord, cond_group_b_ptr));
    const std::uint32_t rule = memory.load16(cond_rule_type_load, cond_set + offsetof(ConditionSet, rule_type));
    frame.compare_rule_zero(rule);
    memory.store32(local_matched_init_store, frame.local(0x14u), 0u);
    if (frame.cond_rule_is_any()) {
        memory.store32(local_req_any_store, frame.local(0x10u), 1u);
    } else {
        const std::uint32_t req = memory.load16(
            cond_count_req_load, cond_set + offsetof(ConditionSet, condition_count));
        memory.store16(local_req_all_store, frame.local(0x10u), req);
    }

    const std::uint32_t cond_cnt_init = memory.load32(
        cond_count_check_load, cond_set + offsetof(ConditionSet, condition_count));
    frame.compare_cond_count_zero(cond_cnt_init);
    memory.store32(local_cond_idx_init_store, frame.local(0x18u), 0u);
    if (!frame.cond_count_positive()) {
        frame.finish_common();
        return;
    }

    std::uint32_t cond_idx = frame.zero_eax();
    bool threshold_met = false;
    for (;;) {
        const std::uint32_t entries = memory.load32(
            cond_entries_ptr_load, cond_set + offsetof(ConditionSet, conditions_ptr));
        const std::uint32_t entry = frame.compute_cond_entry_ptr(entries, cond_idx);
        const std::uint32_t expr = memory.load16(cond_expr_index_load, entry + offsetof(ConditionEntry, expr_index));
        if (frame.cond_expr_valid(expr)) {
            const std::uint32_t ph = memory.load32(prop_handle_cond_reload, frame.local(0x30u));
            frame.call_eval_condition(ph, expr);
            const std::uint32_t entry_fl = memory.load32(
                cond_entry_flags_load, entry + offsetof(ConditionEntry, flags));
            if (frame.cond_result_satisfied(entry_fl)) {
                const std::uint32_t cur_m = memory.load32(local_matched_inc_load, frame.local(0x14u));
                const std::uint32_t next_m = frame.inc_matched(cur_m);
                const std::uint32_t req_m = memory.load16(local_req_cmp_load, frame.local(0x10u));
                frame.compare_matched_req(next_m, req_m);
                memory.store32(local_matched_inc_store, frame.local(0x14u), next_m);
                if (frame.matched_reached_req()) {
                    threshold_met = true;
                    break;
                }
            }
        }

        const std::uint32_t prev_idx = memory.load32(local_cond_idx_reload, frame.local(0x18u));
        const std::uint32_t total_cnt = memory.load32(
            cond_count_loop_load, cond_set + offsetof(ConditionSet, condition_count));
        const std::uint32_t next_idx = frame.inc_cond_idx(prev_idx);
        memory.store32(local_cond_idx_store, frame.local(0x18u), next_idx);
        cond_idx = frame.sextend_cond_idx_and_cmp(next_idx, total_cnt);
        if (!frame.cond_loop_continue()) break;
    }

    if (!threshold_met) {
        frame.finish_unmet();
        return;
    }

    // Condition threshold reached: mark prop triggered and notify its actors.
    const std::uint32_t zflag = memory.load16(cond_zone_flag_load, cond_set + offsetof(ConditionSet, zone_flag));
    frame.compute_trigger_zone(zflag);
    const std::uint32_t ph_trig = memory.load32(prop_handle_trigger_reload, frame.local(0x30u));
    frame.prepare_iter_call(ph_trig);
    memory.store8(prop_triggered_store, prop + offsetof(PropRecord, condition_triggered), 1u);
    frame.call_init_actor_iter();
    std::uint32_t actor_handle = memory.load32(iter_next_actor_load, frame.local(0x28u));

    for (;;) {
        const std::uint32_t globals = memory.load32(notify_ai_globals_load, ai_globals_ptr);
        const std::uint32_t enabled = memory.load8(
            notify_ai_enabled_load, globals + offsetof(AiGlobals, enabled));
        if (!frame.notify_ai_enabled(enabled)) break;
        if (!frame.notify_has_actor(actor_handle)) break;

        const std::uint32_t actors_arr = memory.load32(notify_actors_array_load, ai_actors_array_ptr);
        const std::uint32_t actors_data = memory.load32(
            notify_actors_data_load, actors_arr + offsetof(DataArray, data));
        const std::uint32_t actor = frame.compute_notify_actor_ptr(actor_handle, actors_data);
        const std::uint32_t cur_actor = frame.copy_actor_to_ecx(actor_handle);
        actor_handle = memory.load32(notify_actor_next_load, actor + offsetof(ActorRecord, next_prop_actor));
        (void)memory.load32(local_squad_ptr_reload, frame.local(0x1cu));
        frame.call_notify_actor(cur_actor);
    }

    frame.call_trigger_optional_zone(ph_trig);
    frame.finish_common();
}

} // namespace halo2::native_ai_prop_order_update
