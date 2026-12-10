#pragma once
// Native TU1.5 AI prop and orphan-actor activation sweep (20A160).
// Pure systems logic: computes tick step from game-time tick rate, walks all
// active props in the props DataArray bitmask (evaluating active flag, actor
// check 20A5D0, squad flag, cluster-zone visibility bitset via 20D180/20D2D0,
// and activating/deactivating via 20BEB0/20BF80), then walks the orphan actor
// list (1E96A0, 1E9560, 218B20, 11E600 cluster lookup, and 1E9460).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_activation_sweep {

inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t game_globals_ptr = 0x4f3218u;
inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t bsp_global_ptr = 0x4ecc18u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t active_bsp_index_addr = 0x474c24u;
inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;
inline constexpr std::uint32_t prop_timer_scale_addr = 0x46a100u;
inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t orphan_timeout_scale_addr = 0x46a108u;
inline constexpr std::uint32_t up_vec3_ptr = 0x474d10u;
inline constexpr std::uint32_t half_const_addr = 0x46a178u;

inline constexpr std::uint32_t frame_size = 0x54u;
inline constexpr std::uint32_t visibility_mask_offset = 0x1138u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t squad_stride = 0x7cu;
inline constexpr std::uint32_t bsp_entry_stride = 0x38u;
inline constexpr std::uint32_t zone_stride = 0x88u;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t actor_loc_pos_offset = 0x4ecu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t invalid_index16 = 0xffffu;
inline constexpr std::uint32_t prop_check_flag_arg = 0x200u;
inline constexpr std::uint16_t flags_active_bit = 0x0080u;
inline constexpr std::uint16_t actor_valid_loc_type = 1u;

struct DataArray {
    std::byte pad0[0x20];
    std::uint32_t capacity;
    std::uint32_t datum_size;
    std::byte pad28[0x10];
    std::int32_t count;
    std::byte pad3c[0x08];
    std::uint32_t data;
    std::uint32_t active_bits;
};
static_assert(offsetof(DataArray, capacity) == 0x20u);
static_assert(offsetof(DataArray, datum_size) == 0x24u);
static_assert(offsetof(DataArray, count) == 0x38u);
static_assert(offsetof(DataArray, data) == 0x44u);
static_assert(offsetof(DataArray, active_bits) == 0x48u);

struct GameTimeGlobals {
    std::byte pad0[0x02];
    std::int16_t tick_rate;
    std::byte pad4[0x04];
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x02u);
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x08u);

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t enabled;
    std::byte pad2[0x12];
    std::uint32_t first_orphan_actor;
};
static_assert(offsetof(AiGlobals, enabled) == 0x01u);
static_assert(offsetof(AiGlobals, first_orphan_actor) == 0x14u);

struct ScenarioHeader {
    std::byte pad0[0x16c];
    std::uint32_t structure_bsps;
    std::byte pad170[0xd4];
    std::uint32_t squads;
};
static_assert(offsetof(ScenarioHeader, structure_bsps) == 0x16cu);
static_assert(offsetof(ScenarioHeader, squads) == 0x244u);

struct BspGlobal {
    std::byte pad0[0x9c];
    std::int32_t cluster_count;
};
static_assert(offsetof(BspGlobal, cluster_count) == 0x9cu);

struct BspEntry {
    std::byte pad0[0x34];
    std::uint32_t zones_ptr;
};
static_assert(offsetof(BspEntry, zones_ptr) == 0x34u);

struct SquadRecord {
    std::byte pad0[0x24];
    std::uint32_t flags;
    std::byte pad28[0x54];
};
static_assert(offsetof(SquadRecord, flags) == 0x24u);
static_assert(sizeof(SquadRecord) == squad_stride);

struct PropRecord {
    std::byte pad0[0x02];
    std::uint16_t flags_23;
    std::byte pad4[0x24];
    std::int16_t active_timer;
    std::int16_t squad_index;
    std::byte pad2c[0x4c];
    std::uint32_t activated_tick;
    std::int16_t sleep_ticks;
    std::uint16_t bsp_index;
    std::byte pad80[0x18];
};
static_assert(offsetof(PropRecord, flags_23) == 0x02u);
static_assert(offsetof(PropRecord, active_timer) == 0x28u);
static_assert(offsetof(PropRecord, squad_index) == 0x2au);
static_assert(offsetof(PropRecord, activated_tick) == 0x78u);
static_assert(offsetof(PropRecord, sleep_ticks) == 0x7cu);
static_assert(offsetof(PropRecord, bsp_index) == 0x7eu);
static_assert(sizeof(PropRecord) == prop_stride);

struct ActorRecord {
    std::byte pad0[0x09];
    std::uint8_t active;
    std::byte pada[0x0a];
    std::uint32_t last_seen_tick;
    std::byte pad18[0x08];
    std::uint32_t next_prop_actor;
    std::byte pad24[0x4e0];
    std::uint16_t location_type;
    std::byte pad506[0x06];
    std::uint8_t has_location;
    std::byte pad50d[0x37b];
};
static_assert(offsetof(ActorRecord, active) == 0x09u);
static_assert(offsetof(ActorRecord, last_seen_tick) == 0x14u);
static_assert(offsetof(ActorRecord, next_prop_actor) == 0x20u);
static_assert(offsetof(ActorRecord, location_type) == 0x504u);
static_assert(offsetof(ActorRecord, has_location) == 0x50cu);
static_assert(sizeof(ActorRecord) == actor_stride);

enum class Access : unsigned {
    init_gt_ptr_load,
    init_gt_rate_load,
    init_rate_f32_store,
    init_rate_fld_load,
    init_step_i32_store,
    init_game_globals_load,
    init_ai_globals_load,
    init_bsp_global_load,
    local_vis_mask_store,
    init_ai_enabled_load,
    local_bsp_global_store,
    init_props_arr_load,
    iter_arr_init_store,
    iter_idx_init_store,
    p1_ai_globals_load,
    p1_ai_enabled_load,
    p1_iter_idx_load,
    p1_iter_arr_load,
    p1_arr_count_load,
    p1_arr_bits_load,
    p1_bits_word_load,
    p1_arr_cap_load,
    p1_iter_idx_end_store,
    p1_arr_datum_size_load,
    p1_arr_data_load,
    p1_entry_salt_load,
    p1_iter_idx_found_store,
    p1_props_arr_bsp_load,
    p1_props_data_bsp_load,
    p1_prop_bsp_load,
    p1_active_bsp_load,
    p1_prop_flags23_load,
    local_keep_flag_store,
    p1_prop_act_tick_load,
    local_vis_mask_20a5d0_load,
    local_keep_flag_or_load,
    local_keep_flag_or_store,
    p1_prop_squad_load,
    p1_scen_load,
    p1_scen_squads_load,
    p1_squad_flags_load,
    local_keep_flag_sq_store,
    p1_sleep_ticks_zero_store,
    p1_sleep_gt_ptr_load,
    p1_sleep_gt_rate_load,
    p1_sleep_ticks_cmp_load,
    p1_sleep_squad_cmp_load,
    p1_prop_flags23_deact_load,
    local_step_deact_load,
    p1_prop_act_timer_load,
    p1_prop_act_timer_dec_store,
    local_step_sleep_load,
    p1_sleep_ticks_inc_read,
    p1_sleep_ticks_inc_write,
    local_keep_flag_loop_load,
    local_citer_bsp_load,
    p1_citer_scen_load,
    p1_citer_bsps_load,
    local_citer_zone_load,
    p1_bsp_zones_load,
    local_bsp_global_reload,
    p1_bsp_cluster_cnt_load,
    local_vis_mask_inner_load,
    p1_vis_word_load,
    p1_zone_word_load,
    local_overlap_tmp_store,
    local_keep_flag_citer_store,
    local_keep_flag_after_citer_load,
    p1_act_gt_ptr_load,
    p1_act_gt_rate_load,
    p1_act_timer_scale_load,
    local_act_f32_store,
    local_act_fld_load,
    local_act_i32_store,
    local_act_i16_load,
    p1_prop_act_timer_set_store,
    p1_prop_flags2_act_load,
    p2_ai_globals_load,
    p2_gt_ptr_load,
    p2_orphan_head_load,
    p2_gt_tick_load,
    local_cur_tick_store,
    p2_actors_arr_load,
    p2_actors_data_load,
    p2_actor_next_load,
    local_vis_mask_orphan_load,
    local_cur_tick_seen_load,
    p2_actor_last_seen_store,
    p2_actor_active_load,
    p2_timeout_gt_ptr_load,
    p2_timeout_gt_rate_load,
    p2_timeout_scale_load,
    local_to_f32_store,
    local_to_fld_load,
    local_to_i32_store,
    local_cur_tick_to_load,
    p2_actor_seen_to_load,
    local_to_reload,
    p2_actors_arr_loc_load,
    p2_actors_data_loc_load,
    p2_actor_has_loc_load,
    p2_actor_loc_type_load,
    p2_up_vec_ptr_load,
    p2_half_const_load,
    p2_up_x_load,
    local_pos_x_load,
    local_qpos_x_store,
    p2_up_y_load,
    local_pos_y_load,
    local_qpos_y_store,
    p2_up_z_load,
    local_pos_z_load,
    local_qpos_z_store,
    local_out_cluster_load,
    local_vis_mask_cluster_load,
    p2_cluster_vis_word_load,
    count,
};

template<class Memory, class Frame>
void sweep_prop_activation(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t init_gt = memory.load32(init_gt_ptr_load, game_time_globals_ptr);
    const std::uint32_t init_rate = frame.sextend_init_rate(
        memory.load16(init_gt_rate_load, init_gt + offsetof(GameTimeGlobals, tick_rate)));
    memory.store32(init_rate_f32_store, frame.local(0x04u), frame.cvt_rate_to_f32(init_rate));
    frame.x87_push_f32(memory.load32(init_rate_fld_load, frame.local(0x04u)));
    memory.store32(init_step_i32_store, frame.local(0x08u), frame.x87_spill_i32_pop());

    const std::uint32_t gglob = memory.load32(init_game_globals_load, game_globals_ptr);
    const std::uint32_t aig = memory.load32(init_ai_globals_load, ai_globals_ptr);
    const std::uint32_t bspg = memory.load32(init_bsp_global_load, bsp_global_ptr);
    const std::uint32_t vis_mask = frame.add_vis_mask_offset(gglob);
    memory.store32(local_vis_mask_store, frame.local(0x04u), vis_mask);
    const std::uint32_t en_init = memory.load8(init_ai_enabled_load, aig + offsetof(AiGlobals, enabled));
    frame.test_init_enabled(en_init);
    memory.store32(local_bsp_global_store, frame.local(0x0cu), bspg);
    if (frame.init_ai_is_enabled()) {
        const std::uint32_t parr = memory.load32(init_props_arr_load, ai_props_array_ptr);
        memory.store32(iter_arr_init_store, frame.local(0x30u), parr);
        memory.store32(iter_idx_init_store, frame.local(0x38u), invalid_handle);
    }
    frame.save_callee_regs();

    // Phase 1: Iterate active props via DataArray bitmask.
    for (;;) {
        const std::uint32_t p1_ag = memory.load32(p1_ai_globals_load, ai_globals_ptr);
        const std::uint32_t p1_en = memory.load8(p1_ai_enabled_load, p1_ag + offsetof(AiGlobals, enabled));
        if (!frame.p1_ai_is_enabled(p1_en)) break;

        const std::uint32_t prev_idx = memory.load32(p1_iter_idx_load, frame.local(0x48u));
        std::uint32_t idx = frame.inc_iter_idx(prev_idx);
        const std::uint32_t arr = memory.load32(p1_iter_arr_load, frame.local(0x40u));
        bool found = false;
        if (!frame.iter_index_negative()) {
            const std::uint32_t cnt = memory.load32(p1_arr_count_load, arr + offsetof(DataArray, count));
            if (frame.iter_index_lt_count(idx, cnt)) {
                const std::uint32_t bits = memory.load32(p1_arr_bits_load, arr + offsetof(DataArray, active_bits));
                for (;;) {
                    const std::uint32_t bit_word = memory.load32(p1_bits_word_load, frame.iter_bit_word_addr(bits, idx));
                    if (frame.iter_bit_is_set(bit_word)) {
                        found = !frame.iter_found_invalid(idx);
                        break;
                    }
                    idx = frame.inc_iter_idx(idx);
                    if (!frame.iter_scan_continue(idx, cnt)) break;
                }
            }
        }

        std::uint32_t prop = 0u;
        std::uint32_t prop_idx = 0u;
        if (!found) {
            const std::uint32_t cap = memory.load32(p1_arr_cap_load, arr + offsetof(DataArray, capacity));
            memory.store32(p1_iter_idx_end_store, frame.local(0x48u), cap);
            prop_idx = frame.finalize_iter_not_found();
        } else {
            const std::uint32_t dsz = memory.load32(p1_arr_datum_size_load, arr + offsetof(DataArray, datum_size));
            const std::uint32_t data = memory.load32(p1_arr_data_load, arr + offsetof(DataArray, data));
            const std::uint32_t off = frame.mul_datum_offset(dsz, idx);
            const std::uint32_t salt = frame.sextend_salt(memory.load16(p1_entry_salt_load, off + data));
            prop = frame.add_entry_base_and_shift_salt(off, data, salt);
            memory.store32(p1_iter_idx_found_store, frame.local(0x48u), idx);
            prop_idx = frame.finalize_iter_found(idx, prop);
        }
        if (!frame.has_next_prop(prop)) break;

        const std::uint32_t parr_b = memory.load32(p1_props_arr_bsp_load, ai_props_array_ptr);
        const std::uint32_t pdata_b = memory.load32(p1_props_data_bsp_load, parr_b + offsetof(DataArray, data));
        const std::uint32_t poff_b = frame.scale_prop_for_bsp(prop_idx);
        const std::uint32_t pbsp = memory.load16(
            p1_prop_bsp_load, poff_b + pdata_b + offsetof(PropRecord, bsp_index));
        const std::uint32_t absp = memory.load16(p1_active_bsp_load, active_bsp_index_addr);

        bool do_activate = false;
        if (frame.prop_bsp_matches(pbsp, absp)) {
            frame.zero_ebx();
            const std::uint32_t f23 = memory.load16(p1_prop_flags23_load, prop + offsetof(PropRecord, flags_23));
            std::uint32_t keep = frame.extract_flag9(f23);
            memory.store8(local_keep_flag_store, frame.local(0x13u), keep);
            bool need_20a5d0 = frame.flag9_is_clear();
            if (!need_20a5d0) {
                const std::uint32_t atick = memory.load32(
                    p1_prop_act_tick_load, prop + offsetof(PropRecord, activated_tick));
                need_20a5d0 = frame.activated_tick_is_invalid(atick);
            }
            if (need_20a5d0) {
                (void)memory.load32(local_vis_mask_20a5d0_load, frame.local(0x14u));
                frame.call_prop_actor_check(prop_idx);
                const std::uint32_t cur_k = memory.load8(local_keep_flag_or_load, frame.local(0x13u));
                keep = frame.or_keep_flag(cur_k);
                memory.store8(local_keep_flag_or_store, frame.local(0x13u), keep);
                frame.copy_keep_to_bl(keep);
            }

            bool jump_sleep_inc = false;
            if (!frame.keep_is_nonzero(keep)) {
                const std::uint32_t sq_idx = memory.load16(
                    p1_prop_squad_load, prop + offsetof(PropRecord, squad_index));
                if (!frame.prop_has_squad(sq_idx)) {
                    jump_sleep_inc = true;
                } else {
                    const std::uint32_t sc = memory.load32(p1_scen_load, scenario_ptr);
                    const std::uint32_t sqs = memory.load32(p1_scen_squads_load, sc + offsetof(ScenarioHeader, squads));
                    const std::uint32_t sq_ptr = frame.compute_prop_squad_ptr(sq_idx, sqs);
                    if (!frame.prop_squad_nonnull()) {
                        jump_sleep_inc = true;
                    } else {
                        const std::uint32_t sq_fl = memory.load32(
                            p1_squad_flags_load, sq_ptr + offsetof(SquadRecord, flags));
                        keep = frame.extract_squad_flag1(sq_fl);
                        memory.store8(local_keep_flag_sq_store, frame.local(0x13u), keep);
                        frame.copy_al_to_bl(keep);
                        if (frame.squad_flag1_is_clear()) {
                            jump_sleep_inc = true;
                        }
                    }
                }
            }

            bool run_sleep_check = false;
            if (!jump_sleep_inc) {
                frame.test_bl(keep);
                memory.store16(p1_sleep_ticks_zero_store, prop + offsetof(PropRecord, sleep_ticks), 0u);
                if (frame.keep_nonzero_after_zero()) {
                    do_activate = true;
                } else {
                    run_sleep_check = true;
                }
            } else {
                const std::uint32_t step16 = memory.load16(local_step_sleep_load, frame.local(0x18u));
                const std::uint32_t cur_st = memory.load16(
                    p1_sleep_ticks_inc_read, prop + offsetof(PropRecord, sleep_ticks));
                memory.store16(p1_sleep_ticks_inc_write, prop + offsetof(PropRecord, sleep_ticks),
                    frame.add_sleep_ticks(cur_st, step16));
                run_sleep_check = true;
            }

            if (run_sleep_check) {
                const std::uint32_t gt = memory.load32(p1_sleep_gt_ptr_load, game_time_globals_ptr);
                const std::uint32_t tr = frame.sextend_eax(
                    memory.load16(p1_sleep_gt_rate_load, gt + offsetof(GameTimeGlobals, tick_rate)));
                const std::uint32_t st = frame.sextend_edx(
                    memory.load16(p1_sleep_ticks_cmp_load, prop + offsetof(PropRecord, sleep_ticks)));
                if (frame.sleep_ticks_lt_window(st, tr)) {
                    const std::uint32_t sq_chk = memory.load16(
                        p1_sleep_squad_cmp_load, prop + offsetof(PropRecord, squad_index));
                    if (frame.sleep_prop_has_squad(sq_chk)) {
                        const std::uint32_t first_cl = frame.call_cluster_iter_init_and_next(prop_idx);
                        if (frame.cluster_iter_valid(first_cl)) {
                            for (;;) {
                                if (frame.cluster_keep_is_nonzero()) {
                                    do_activate = true;
                                    break;
                                }
                                const std::uint32_t bsp_i = memory.load16(local_citer_bsp_load, frame.local(0x56u));
                                const std::uint32_t sc = memory.load32(p1_citer_scen_load, scenario_ptr);
                                const std::uint32_t bsp_off = frame.scale_bsp_entry(bsp_i);
                                const std::uint32_t bsps = memory.load32(
                                    p1_citer_bsps_load, sc + offsetof(ScenarioHeader, structure_bsps));
                                const std::uint32_t z_i = frame.sextend_ecx(
                                    memory.load16(local_citer_zone_load, frame.local(0x52u)));
                                const std::uint32_t zones = memory.load32(
                                    p1_bsp_zones_load, bsp_off + bsps + offsetof(BspEntry, zones_ptr));
                                const std::uint32_t z_off = frame.scale_zone_entry(z_i);
                                const std::uint32_t bg = memory.load32(local_bsp_global_reload, frame.local(0x1cu));
                                const std::uint32_t cl_cnt = memory.load32(
                                    p1_bsp_cluster_cnt_load, bg + offsetof(BspGlobal, cluster_count));
                                std::int32_t w_idx = frame.init_word_overlap_scan(cl_cnt, z_off, zones);
                                if (frame.word_scan_nonneg()) {
                                    std::uint32_t z_word_ptr = frame.init_zone_word_ptr(w_idx);
                                    for (;;) {
                                        const std::uint32_t vm = memory.load32(
                                            local_vis_mask_inner_load, frame.local(0x14u));
                                        const std::uint32_t vw = memory.load32(
                                            p1_vis_word_load, vm + std::uint32_t(w_idx) * 4u);
                                        const std::uint32_t zw = memory.load32(p1_zone_word_load, z_word_ptr);
                                        const std::uint32_t ov = frame.and_overlap_words(vw, zw);
                                        memory.store32(local_overlap_tmp_store, frame.local(0x28u), ov);
                                        frame.record_overlap_if_nonzero();
                                        const auto [next_w, next_ptr, cont] = frame.step_word_overlap_scan();
                                        w_idx = next_w;
                                        z_word_ptr = next_ptr;
                                        if (!cont) break;
                                    }
                                }
                                memory.store8(local_keep_flag_citer_store, frame.local(0x13u), frame.dl_byte());
                                const std::uint32_t next_cl = frame.call_cluster_iter_next();
                                if (frame.cluster_iter_valid(next_cl)) {
                                    (void)memory.load8(local_keep_flag_loop_load, frame.local(0x13u));
                                    continue;
                                }
                                const std::uint32_t final_k = memory.load8(
                                    local_keep_flag_after_citer_load, frame.local(0x13u));
                                if (frame.after_citer_keep_nonzero(final_k)) {
                                    do_activate = true;
                                }
                                break;
                            }
                        }
                    }
                }
            }
        }

        if (do_activate) {
            const std::uint32_t gt = memory.load32(p1_act_gt_ptr_load, game_time_globals_ptr);
            const std::uint32_t tr = frame.sextend_edx(
                memory.load16(p1_act_gt_rate_load, gt + offsetof(GameTimeGlobals, tick_rate)));
            const std::uint32_t scaled = frame.scale_active_timer(
                tr, memory.load32(p1_act_timer_scale_load, prop_timer_scale_addr));
            memory.store32(local_act_f32_store, frame.local(0x20u), scaled);
            frame.x87_push_f32(memory.load32(local_act_fld_load, frame.local(0x20u)));
            memory.store32(local_act_i32_store, frame.local(0x24u), frame.x87_spill_i32_pop());
            const std::uint32_t timer16 = memory.load16(local_act_i16_load, frame.local(0x24u));
            memory.store16(p1_prop_act_timer_set_store, prop + offsetof(PropRecord, active_timer), timer16);
            const std::uint32_t f2 = memory.load8(p1_prop_flags2_act_load, prop + offsetof(PropRecord, flags_23));
            if (!frame.prop_already_active_bit7(f2)) {
                frame.call_activate_prop(prop_idx);
            }
            continue;
        }

        // Deactivate / countdown branch (L20a325..L20a430).
        const std::uint32_t f23_d = memory.load16(p1_prop_flags23_deact_load, prop + offsetof(PropRecord, flags_23));
        bool do_deact_check = true;
        if (frame.prop_active_bit7_set_word(f23_d)) {
            const std::uint32_t step = memory.load32(local_step_deact_load, frame.local(0x18u));
            frame.zero_eax();
            const std::uint32_t cur_t = memory.load16(p1_prop_act_timer_load, prop + offsetof(PropRecord, active_timer));
            if (frame.prop_timer_gt_step(cur_t, step)) {
                memory.store16(p1_prop_act_timer_dec_store, prop + offsetof(PropRecord, active_timer),
                    frame.sub_prop_timer(cur_t, step));
                do_deact_check = false;
            }
        }
        if (do_deact_check && frame.prop_cx_nonzero_deactivate()) {
            frame.call_deactivate_prop(prop_idx);
        }
    }

    // Phase 2: Orphan actor activation sweep.
    const std::uint32_t p2_ag = memory.load32(p2_ai_globals_load, ai_globals_ptr);
    const std::uint32_t p2_gt = memory.load32(p2_gt_ptr_load, game_time_globals_ptr);
    std::uint32_t orphan = memory.load32(p2_orphan_head_load, p2_ag + offsetof(AiGlobals, first_orphan_actor));
    frame.compare_orphan_valid(orphan);
    const std::uint32_t cur_tick = memory.load32(p2_gt_tick_load, p2_gt + offsetof(GameTimeGlobals, tick_count));
    memory.store32(local_cur_tick_store, frame.local(0x18u), cur_tick);
    if (frame.orphan_handle_valid()) {
        for (;;) {
            const std::uint32_t a_arr = memory.load32(p2_actors_arr_load, ai_actors_array_ptr);
            const std::uint32_t a_data = memory.load32(p2_actors_data_load, a_arr + offsetof(DataArray, data));
            const std::uint32_t a_off = frame.scale_orphan_actor(orphan);
            const std::uint32_t cur_actor = frame.save_cur_orphan(orphan);
            orphan = memory.load32(p2_actor_next_load, a_off + a_data + offsetof(ActorRecord, next_prop_actor));
            const std::uint32_t actor = frame.add_orphan_base_and_prep_1e96a0(a_off, a_data, cur_actor);
            if (frame.call_orphan_can_activate()) {
                const std::uint32_t vm = memory.load32(local_vis_mask_orphan_load, frame.local(0x14u));
                if (frame.call_orphan_actor_check(cur_actor, vm)) {
                    const std::uint32_t tick_now = memory.load32(local_cur_tick_seen_load, frame.local(0x18u));
                    memory.store32(p2_actor_last_seen_store, actor + offsetof(ActorRecord, last_seen_tick), tick_now);
                } else {
                    const std::uint32_t act_b = memory.load8(
                        p2_actor_active_load, actor + offsetof(ActorRecord, active));
                    if (frame.orphan_is_currently_active(act_b)) {
                        const std::uint32_t to_gt = memory.load32(p2_timeout_gt_ptr_load, game_time_globals_ptr);
                        const std::uint32_t to_tr = frame.sextend_edx(
                            memory.load16(p2_timeout_gt_rate_load, to_gt + offsetof(GameTimeGlobals, tick_rate)));
                        const std::uint32_t to_scaled = frame.scale_orphan_timeout(
                            to_tr, memory.load32(p2_timeout_scale_load, orphan_timeout_scale_addr));
                        memory.store32(local_to_f32_store, frame.local(0x24u), to_scaled);
                        frame.x87_push_f32(memory.load32(local_to_fld_load, frame.local(0x24u)));
                        memory.store32(local_to_i32_store, frame.local(0x20u), frame.x87_spill_i32_pop());
                        const std::uint32_t now_t = memory.load32(local_cur_tick_to_load, frame.local(0x18u));
                        const std::uint32_t seen_t = memory.load32(
                            p2_actor_seen_to_load, actor + offsetof(ActorRecord, last_seen_tick));
                        const std::uint32_t lim_t = memory.load32(local_to_reload, frame.local(0x20u));
                        if (frame.orphan_within_timeout(now_t, seen_t, lim_t)) {
                            const std::uint32_t la_arr = memory.load32(p2_actors_arr_loc_load, ai_actors_array_ptr);
                            const std::uint32_t la_data = memory.load32(
                                p2_actors_data_loc_load, la_arr + offsetof(DataArray, data));
                            const std::uint32_t la_off = frame.scale_orphan_loc_actor(cur_actor);
                            const std::uint32_t has_loc = memory.load8(
                                p2_actor_has_loc_load, la_off + la_data + offsetof(ActorRecord, has_location));
                            const std::uint32_t la_ptr = frame.add_orphan_loc_base(la_off, la_data);
                            if (frame.orphan_has_location(has_loc)) {
                                const std::uint32_t ltype = memory.load16(
                                    p2_actor_loc_type_load, la_ptr + offsetof(ActorRecord, location_type));
                                if (frame.orphan_location_type_valid(ltype)) {
                                    frame.call_get_actor_pos(actor);
                                    const std::uint32_t up = memory.load32(p2_up_vec_ptr_load, up_vec3_ptr);
                                    (void)memory.load32(p2_half_const_load, half_const_addr);
                                    (void)memory.load32(p2_up_x_load, up + 0x00u);
                                    const std::uint32_t qx = frame.offset_pos_component(
                                        memory.load32(local_pos_x_load, frame.local(0x30u)));
                                    memory.store32(local_qpos_x_store, frame.local(0x3cu), qx);
                                    (void)memory.load32(p2_up_y_load, up + 0x04u);
                                    const std::uint32_t qy = frame.offset_pos_component(
                                        memory.load32(local_pos_y_load, frame.local(0x34u)));
                                    memory.store32(local_qpos_y_store, frame.local(0x40u), qy);
                                    (void)memory.load32(p2_up_z_load, up + 0x08u);
                                    const std::uint32_t qz = frame.offset_pos_component(
                                        memory.load32(local_pos_z_load, frame.local(0x38u)));
                                    frame.prepare_cluster_query_args();
                                    memory.store32(local_qpos_z_store, frame.local(0x44u), qz);
                                    frame.call_cluster_query();
                                    const std::uint32_t cl = memory.load32(local_out_cluster_load, frame.local(0x2cu));
                                    if (frame.orphan_cluster_valid(cl)) {
                                        const std::uint32_t cl_sext = frame.sextend_cluster_and_mask(cl);
                                        const std::uint32_t vm_c = memory.load32(
                                            local_vis_mask_cluster_load, frame.local(0x14u));
                                        const std::uint32_t cword = memory.load32(
                                            p2_cluster_vis_word_load, frame.cluster_word_addr(vm_c, cl_sext));
                                        frame.set_bl_from_cluster_bit(cword);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            frame.call_orphan_set_active(cur_actor);
            if (!frame.orphan_has_more(orphan)) break;
        }
    }

    frame.finish();
}

} // namespace halo2::native_ai_prop_activation_sweep
