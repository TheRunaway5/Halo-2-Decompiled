#pragma once
// Native TU1.5 teleporter pair tick and teleport execution (1A6A40).
// Pure logic: decrements pair cooldown if active; otherwise finds the closest
// unmounted player within trigger radius at the entrance flag, probes exit
// clearance (1A66B0), and either teleports the unit with rotated facing/camera
// and sets cooldown ticks, or throttles blocked HUD/audio notifications
// (1A6530, B2CD0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_teleporter_pair_tick {

inline constexpr std::uint32_t scenario_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t trigger_radius_sq_global = 0x46a130u;
inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t teleport_param_global = 0x474d10u;
inline constexpr std::uint32_t game_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;

inline constexpr std::uint32_t player_iter_next_target = 0x1a8f10u;
inline constexpr std::uint32_t object_center_target = 0xbbe00u;
inline constexpr std::uint32_t telemetry_event_target = 0x1a87a0u;
inline constexpr std::uint32_t normalize_vec3_target = 0x30bd0u;
inline constexpr std::uint32_t physics_reset_target = 0xbba80u;
inline constexpr std::uint32_t object_teleport_target = 0xb95d0u;
inline constexpr std::uint32_t camera_snap_target = 0x18a2a0u;

inline constexpr std::uint32_t netgame_flag_stride_shift = 5u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t teleported_flag_bit = 0x1u;
inline constexpr std::uint32_t telemetry_event_kind = 0x16u;
inline constexpr std::uint32_t blocked_timer_shift = 2u;
inline constexpr std::uint32_t frame_bytes = 0x44u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct TeleporterPair {
    std::uint32_t entrance_flag_index;
    std::uint32_t exit_flag_index;
    std::uint32_t cooldown_ticks;
    std::uint32_t blocked_timer_ticks;
};
static_assert(offsetof(TeleporterPair, entrance_flag_index) == 0x0u);
static_assert(offsetof(TeleporterPair, exit_flag_index) == 0x4u);
static_assert(offsetof(TeleporterPair, cooldown_ticks) == 0x8u);
static_assert(offsetof(TeleporterPair, blocked_timer_ticks) == 0xcu);

struct ScenarioHeader {
    std::uint8_t reserved[0x11c];
    std::uint32_t netgame_flags_ptr;
};
static_assert(offsetof(ScenarioHeader, netgame_flags_ptr) == 0x11cu);

struct NetgameFlag {
    std::uint32_t pos_x_bits;
    std::uint32_t pos_y_bits;
    std::uint32_t pos_z_bits;
    std::uint32_t facing_bits;
    std::uint8_t reserved[0x10];
};
static_assert(sizeof(NetgameFlag) == 0x20u);

struct PlayerTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayerTable, data_ptr) == 0x44u);

struct PlayerRecord {
    std::uint8_t reserved[0x3];
    std::uint8_t flags_byte3;
    std::uint8_t reserved2[0x24];
    std::int16_t local_user_index;
    std::uint16_t pad;
    std::uint32_t unit_handle;
    std::uint8_t reserved3[0x1ec];
};
static_assert(sizeof(PlayerRecord) == 0x21cu);
static_assert(offsetof(PlayerRecord, flags_byte3) == 0x3u);
static_assert(offsetof(PlayerRecord, local_user_index) == 0x28u);
static_assert(offsetof(PlayerRecord, unit_handle) == 0x2cu);

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct UnitObject {
    std::uint8_t reserved[0x14];
    std::uint32_t parent_handle;
    std::uint8_t reserved2[0x58];
    std::uint32_t forward_x_bits;
    std::uint32_t forward_y_bits;
    std::uint32_t forward_z_bits;
};
static_assert(offsetof(UnitObject, parent_handle) == 0x14u);
static_assert(offsetof(UnitObject, forward_x_bits) == 0x70u);

struct GameGlobals {
    std::uint8_t reserved[0x16c];
    std::uint32_t matg_tag_datum;
};
static_assert(offsetof(GameGlobals, matg_tag_datum) == 0x16cu);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct MatgDefinition {
    std::uint8_t reserved[0xc];
    std::uint32_t mp_info_ptr;
};
static_assert(offsetof(MatgDefinition, mp_info_ptr) == 0xcu);

struct MpInfoBlock {
    std::uint8_t reserved[0x534];
    std::uint32_t runtime_data_ptr;
};
static_assert(offsetof(MpInfoBlock, runtime_data_ptr) == 0x534u);

struct MpRuntimeData {
    std::uint32_t reserved;
    std::uint32_t cooldown_seconds_bits;
};
static_assert(offsetof(MpRuntimeData, cooldown_seconds_bits) == 0x4u);

struct GameTimeGlobals {
    std::uint16_t reserved;
    std::int16_t tick_rate;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x2u);

namespace teleporter_pair_tick {

enum class Access : unsigned {
    arg_pair_ptr_read,
    cooldown_read,
    entrance_flag_read,
    scenario_ptr_read,
    netgame_flags_read,
    radius_sq_read,
    flag_pos_x_read, local_pos_x_write,
    flag_pos_y_read, flag_pos_z_read,
    local_best_dist_init_write,
    flag_facing_read,
    players_table_init_read,
    local_pos_y_write, local_pos_z_write, local_facing_write,
    iter_table_write, iter_slot_write, iter_handle_write,
    pos_z_xmm5_read, pos_y_xmm6_read, pos_x_xmm7_read,
    iter_player_ptr_read, iter_unit_handle_read,
    object_table_loop_read, object_data_loop_read,
    center_y_read, center_x_read, center_z_read,
    object_ptr_loop_read, parent_handle_loop_read,
    best_dist_cmp_read, iter_handle_win_read, best_dist_update_write,
    players_table_sel_read, players_data_sel_read, player_flags3_check_read,
    sel_unit_handle_read, object_table_fwd_read, object_data_fwd_read, object_ptr_fwd_read,
    fwd_x_read, fwd_y_read, fwd_z_read,
    local_fwd_z_write, exit_flag_read, local_fwd_x_write, local_fwd_y_write,
    player_flags3_or_read, player_flags3_or_write,
    telem_d0_write, telem_d7_write, telem_kind_write,
    telem_inv0_write, telem_inv1_write, telem_inv2_write, telem_invw_write,
    telem_p1_write, telem_p0_write,
    rot_fy_read, rot_fx_read, local_rot_z_zero_write,
    rot_exit_facing_read, rot_ent_facing_read,
    local_rot_x_write, local_rot_y_write,
    unit_handle_reset_read,
    unit_handle_tp_read, tp_param_read,
    player_user_idx_cam_read,
    game_globals_read, matg_datum_read, tag_instances_read, matg_def_read,
    mp_info_read, mp_runtime_read, game_time_cd_read, tick_rate_cd_read,
    cooldown_secs_read, local_cd_float_write, local_cd_float_x87_read,
    local_cd_int_write, local_cd_int_read, pair_cooldown_write,
    pair_blocked_clear_write,
    players_table_blk_read, players_data_blk_read, pair_blocked_read,
    pair_blocked_dec_write,
    game_time_blk_read, tick_rate_blk_read, pair_blocked_reset_write,
    player_user_idx_blk_read, unit_handle_blk_read,
    pair_cooldown_dec_write,
};

enum class Outcome : unsigned {
    cooldown_decremented,
    no_players,
    no_candidate_in_range,
    candidate_already_teleported,
    teleported_no_camera,
    teleported_with_camera,
    blocked_timer_decremented,
    blocked_notified_no_hud,
    blocked_notified_with_hud,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame_and_push_ebp(frame_bytes);
    const std::uint32_t pair = memory.load32(arg_pair_ptr_read, frame.esp_off(0x4cu));
    const std::uint32_t cooldown = memory.load32(cooldown_read, pair + offsetof(TeleporterPair, cooldown_ticks));
    if (frame.is_nonzero(cooldown)) {
        const std::uint32_t next_cd = frame.dec_eax(cooldown);
        memory.store32(pair_cooldown_dec_write, pair + offsetof(TeleporterPair, cooldown_ticks), next_cd);
        frame.finish_cooldown(frame_bytes, ret_pop_bytes);
        return Outcome::cooldown_decremented;
    }

    const std::uint32_t ent_idx = memory.load32(entrance_flag_read, pair + offsetof(TeleporterPair, entrance_flag_index));
    const std::uint32_t scen = memory.load32(scenario_ptr_read, scenario_ptr_global);
    const std::uint32_t flags_base = memory.load32(netgame_flags_read, scen + offsetof(ScenarioHeader, netgame_flags_ptr));
    const std::uint32_t rsq = memory.load32(radius_sq_read, trigger_radius_sq_global);
    const std::uint32_t flag_ptr = frame.compute_flag_ptr_and_xmm0(ent_idx, flags_base, rsq, netgame_flag_stride_shift);
    const std::uint32_t px = memory.load32(flag_pos_x_read, flag_ptr + offsetof(NetgameFlag, pos_x_bits));
    frame.push_ebx();
    memory.store32(local_pos_x_write, frame.esp_off(0xcu), px);
    const std::uint32_t py = memory.load32(flag_pos_y_read, flag_ptr + offsetof(NetgameFlag, pos_y_bits));
    const std::uint32_t pz = memory.load32(flag_pos_z_read, flag_ptr + offsetof(NetgameFlag, pos_z_bits));
    frame.push_esi();
    memory.store32(local_best_dist_init_write, frame.esp_off(0x54u), frame.xmm0_bits());
    const std::uint32_t ent_facing = memory.load32(flag_facing_read, flag_ptr + offsetof(NetgameFlag, facing_bits));
    const std::uint32_t ptbl = memory.load32(players_table_init_read, players_table_global);
    frame.init_iter_regs(ent_facing);
    memory.store32(local_pos_y_write, frame.esp_off(0x18u), py);
    memory.store32(local_pos_z_write, frame.esp_off(0x1cu), pz);
    memory.store32(local_facing_write, frame.esp_off(0x10u), frame.xmm0_bits());
    memory.store32(iter_table_write, frame.esp_off(0x24u), ptbl);
    memory.store32(iter_slot_write, frame.esp_off(0x2cu), invalid_handle);
    memory.store32(iter_handle_write, frame.esp_off(0x28u), invalid_handle);

    if (!frame.call_iter_first(player_iter_next_target)) {
        frame.pop_edi_esi_ebx_and_clear_blocked_pre();
        memory.store32(pair_blocked_clear_write, pair + offsetof(TeleporterPair, blocked_timer_ticks), 0u);
        frame.finish_cleared(frame_bytes, ret_pop_bytes);
        return Outcome::no_players;
    }

    const std::uint32_t ez = memory.load32(pos_z_xmm5_read, frame.esp_off(0x1cu));
    const std::uint32_t ey = memory.load32(pos_y_xmm6_read, frame.esp_off(0x18u));
    const std::uint32_t ex = memory.load32(pos_x_xmm7_read, frame.esp_off(0x14u));
    frame.load_ent_pos_xmms(ez, ey, ex);

    do {
        const std::uint32_t p = memory.load32(iter_player_ptr_read, frame.esp_off(0x20u));
        const std::uint32_t uh = memory.load32(iter_unit_handle_read, p + offsetof(PlayerRecord, unit_handle));
        frame.call_object_center(uh, object_center_target);

        const std::uint32_t otbl = memory.load32(object_table_loop_read, object_header_table_global);
        const std::uint32_t odata = memory.load32(object_data_loop_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
        const std::uint32_t cy = memory.load32(center_y_read, frame.esp_off(0x18u));
        const std::uint32_t cx = memory.load32(center_x_read, frame.esp_off(0x14u));
        const std::uint32_t cz = memory.load32(center_z_read, frame.esp_off(0x1cu));
        const std::uint32_t ooff = frame.compute_center_y_and_obj_off(cy, cx, cz, uh, handle_index_mask);
        const std::uint32_t obj = memory.load32(object_ptr_loop_read, odata + ooff + offsetof(ObjectHeaderEntry, object_ptr));
        const std::uint32_t par = memory.load32(parent_handle_loop_read, obj + offsetof(UnitObject, parent_handle));
        if (frame.finish_dist_sq_and_is_unmounted(par, invalid_handle)) {
            const std::uint32_t best_d = memory.load32(best_dist_cmp_read, frame.esp_off(0x58u));
            if (frame.is_closer(best_d)) {
                (void)memory.load32(iter_handle_win_read, frame.esp_off(0x28u));
                memory.store32(best_dist_update_write, frame.esp_off(0x58u), frame.xmm0_bits());
            }
        }
    } while (frame.call_iter_next(player_iter_next_target));

    if (frame.is_ebx_invalid(invalid_handle)) {
        frame.pop_edi_esi_ebx_and_clear_blocked_pre();
        memory.store32(pair_blocked_clear_write, pair + offsetof(TeleporterPair, blocked_timer_ticks), 0u);
        frame.finish_cleared(frame_bytes, ret_pop_bytes);
        return Outcome::no_candidate_in_range;
    }

    const std::uint32_t ptbl_s = memory.load32(players_table_sel_read, players_table_global);
    const std::uint32_t pdata_s = memory.load32(players_data_sel_read, ptbl_s + offsetof(PlayerTable, data_ptr));
    const std::uint32_t sel_player = frame.resolve_selected_player(pdata_s, handle_index_mask, player_stride);
    const std::uint8_t flags3 = memory.load8(player_flags3_check_read, sel_player + offsetof(PlayerRecord, flags_byte3));
    if (frame.is_already_teleported(flags3, teleported_flag_bit)) {
        frame.pop_edi_esi_ebx_and_clear_blocked_pre();
        memory.store32(pair_blocked_clear_write, pair + offsetof(TeleporterPair, blocked_timer_ticks), 0u);
        frame.finish_cleared(frame_bytes, ret_pop_bytes);
        return Outcome::candidate_already_teleported;
    }

    if (frame.call_exit_probe(pair)) {
        // Exit blocked (L1a6cda).
        const std::uint32_t ptbl_b = memory.load32(players_table_blk_read, players_table_global);
        const std::uint32_t pdata_b = memory.load32(players_data_blk_read, ptbl_b + offsetof(PlayerTable, data_ptr));
        const std::uint32_t blk_timer = memory.load32(pair_blocked_read, pair + offsetof(TeleporterPair, blocked_timer_ticks));
        const std::uint32_t blk_player = frame.add_edi_to_pdata(pdata_b);
        if (frame.is_signed_gt_zero(blk_timer)) {
            const std::uint32_t dec_t = frame.pop_edi_esi_dec_pop_ebx(blk_timer);
            memory.store32(pair_blocked_dec_write, pair + offsetof(TeleporterPair, blocked_timer_ticks), dec_t);
            frame.finish_blocked_dec(frame_bytes, ret_pop_bytes);
            return Outcome::blocked_timer_decremented;
        }
        const std::uint32_t gt = memory.load32(game_time_blk_read, game_time_globals_global);
        const std::uint16_t tr = memory.load16(tick_rate_blk_read, gt + offsetof(GameTimeGlobals, tick_rate));
        const std::uint32_t reset_t = frame.shift_tick_rate(tr, blocked_timer_shift);
        memory.store32(pair_blocked_reset_write, pair + offsetof(TeleporterPair, blocked_timer_ticks), reset_t);
        const std::uint16_t uidx = memory.load16(player_user_idx_blk_read, blk_player + offsetof(PlayerRecord, local_user_index));
        const bool show_hud = !frame.is_u16_invalid(uidx);
        if (show_hud) {
            frame.call_blocked_hud();
        }
        const std::uint32_t blk_uh = memory.load32(unit_handle_blk_read, blk_player + offsetof(PlayerRecord, unit_handle));
        frame.call_blocked_notify(blk_uh);
        frame.finish_blocked_notified(frame_bytes, ret_pop_bytes);
        return show_hud ? Outcome::blocked_notified_with_hud : Outcome::blocked_notified_no_hud;
    }

    // Exit clear: execute teleport!
    const std::uint32_t sel_uh = memory.load32(sel_unit_handle_read, sel_player + offsetof(PlayerRecord, unit_handle));
    const std::uint32_t otbl_f = memory.load32(object_table_fwd_read, object_header_table_global);
    const std::uint32_t ooff_f = frame.compute_obj_off_eax(sel_uh, handle_index_mask);
    const std::uint32_t odata_f = memory.load32(object_data_fwd_read, otbl_f + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t obj_f = memory.load32(object_ptr_fwd_read, odata_f + ooff_f + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t fwd_ptr = frame.add_fwd_offset(obj_f, offsetof(UnitObject, forward_x_bits));
    const std::uint32_t fx = memory.load32(fwd_x_read, fwd_ptr + 0u);
    const std::uint32_t fy = memory.load32(fwd_y_read, fwd_ptr + 4u);
    const std::uint32_t fz = memory.load32(fwd_z_read, fwd_ptr + 8u);
    memory.store32(local_fwd_z_write, frame.esp_off(0x1cu), fz);
    const std::uint32_t exit_idx = memory.load32(exit_flag_read, pair + offsetof(TeleporterPair, exit_flag_index));
    memory.store32(local_fwd_x_write, frame.esp_off(0x14u), fx);
    memory.store32(local_fwd_y_write, frame.esp_off(0x18u), fy);
    frame.call_flag_pose(exit_idx);

    const std::uint8_t cur_f3 = memory.load8(player_flags3_or_read, sel_player + offsetof(PlayerRecord, flags_byte3));
    const std::uint8_t new_f3 = frame.or_flag(cur_f3, teleported_flag_bit);
    memory.store8(player_flags3_or_write, sel_player + offsetof(PlayerRecord, flags_byte3), new_f3);

    frame.prep_telemetry_regs();
    memory.store32(telem_d0_write, frame.esp_off(0x30u), 0u);
    memory.store32(telem_d7_write, frame.esp_off(0x4cu), 0u);
    frame.set_eax_telemetry_buf();
    memory.store32(telem_kind_write, frame.esp_off(0x34u), telemetry_event_kind);
    memory.store32(telem_inv0_write, frame.esp_off(0x40u), invalid_handle);
    memory.store32(telem_inv1_write, frame.esp_off(0x44u), invalid_handle);
    memory.store32(telem_inv2_write, frame.esp_off(0x48u), invalid_handle);
    memory.store16(telem_invw_write, frame.esp_off(0x50u), 0xffffu);
    memory.store32(telem_p1_write, frame.esp_off(0x3cu), frame.ebx_val());
    memory.store32(telem_p0_write, frame.esp_off(0x38u), frame.ebx_val());
    frame.call_telemetry(telemetry_event_target);

    const std::uint32_t rfy = memory.load32(rot_fy_read, frame.esp_off(0x18u));
    const std::uint32_t rfx = memory.load32(rot_fx_read, frame.esp_off(0x14u));
    frame.x87_atan2_and_zero_xmm0(rfy, rfx);
    memory.store32(local_rot_z_zero_write, frame.esp_off(0x1cu), frame.xmm0_bits());
    const std::uint32_t ex_fac = memory.load32(rot_exit_facing_read, frame.esp_off(0x58u));
    const std::uint32_t en_fac = memory.load32(rot_ent_facing_read, frame.esp_off(0x10u));
    const std::uint32_t cos_b = frame.x87_rotate_cos(ex_fac, en_fac);
    memory.store32(local_rot_x_write, frame.esp_off(0x14u), cos_b);
    const std::uint32_t sin_b = frame.x87_rotate_sin();
    memory.store32(local_rot_y_write, frame.esp_off(0x18u), sin_b);
    frame.call_normalize(normalize_vec3_target);

    const std::uint32_t uh_rst = memory.load32(unit_handle_reset_read, sel_player + offsetof(PlayerRecord, unit_handle));
    frame.call_physics_reset(uh_rst, physics_reset_target);

    const std::uint32_t uh_tp = memory.load32(unit_handle_tp_read, sel_player + offsetof(PlayerRecord, unit_handle));
    const std::uint32_t tp_param = memory.load32(tp_param_read, teleport_param_global);
    frame.call_object_teleport(uh_tp, tp_param, object_teleport_target);

    const std::uint16_t cam_uidx = memory.load16(player_user_idx_cam_read, sel_player + offsetof(PlayerRecord, local_user_index));
    const bool snapped_cam = frame.check_camera_snap(cam_uidx);
    if (snapped_cam) {
        frame.call_camera_snap(cam_uidx, camera_snap_target);
    }

    const std::uint32_t gglob = memory.load32(game_globals_read, game_globals_global);
    const std::uint32_t matg_d = memory.load32(matg_datum_read, gglob + offsetof(GameGlobals, matg_tag_datum));
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t toff = frame.compute_tag_off(matg_d, handle_index_mask, tag_entry_shift);
    const std::uint32_t matg = memory.load32(matg_def_read, tags + toff + offsetof(TagInstance, definition_ptr));
    const std::uint32_t mp_info = memory.load32(mp_info_read, matg + offsetof(MatgDefinition, mp_info_ptr));
    const std::uint32_t mp_rt = memory.load32(mp_runtime_read, mp_info + offsetof(MpInfoBlock, runtime_data_ptr));
    const std::uint32_t gt_cd = memory.load32(game_time_cd_read, game_time_globals_global);
    const std::uint16_t tr_cd = memory.load16(tick_rate_cd_read, gt_cd + offsetof(GameTimeGlobals, tick_rate));
    const std::uint32_t cd_secs = memory.load32(cooldown_secs_read, mp_rt + offsetof(MpRuntimeData, cooldown_seconds_bits));
    frame.compute_cooldown_float(tr_cd, cd_secs);
    memory.store32(local_cd_float_write, frame.esp_off(0x58u), frame.xmm0_bits());
    const std::uint32_t cd_fb = memory.load32(local_cd_float_x87_read, frame.esp_off(0x58u));
    const std::uint32_t cd_int = frame.x87_cooldown_int(cd_fb);
    memory.store32(local_cd_int_write, frame.esp_off(0x10u), cd_int);
    const std::uint32_t cd_val = memory.load32(local_cd_int_read, frame.esp_off(0x10u));
    memory.store32(pair_cooldown_write, pair + offsetof(TeleporterPair, cooldown_ticks), cd_val);

    frame.pop_edi_esi_ebx_and_clear_blocked_pre();
    memory.store32(pair_blocked_clear_write, pair + offsetof(TeleporterPair, blocked_timer_ticks), 0u);
    frame.finish_cleared(frame_bytes, ret_pop_bytes);
    return snapped_cam ? Outcome::teleported_with_camera : Outcome::teleported_no_camera;
}

} // namespace teleporter_pair_tick
} // namespace halo2::native_teleporter_pair_tick
