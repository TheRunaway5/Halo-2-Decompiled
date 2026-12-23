#pragma once
// Pure native domain logic for vehicle observer/director camera update (247140).
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_director_update_camera {

inline constexpr std::uint32_t kGameEngineGlobalsPtrAddr = 0x4f3218u;
inline constexpr std::uint32_t kHalfSecondScaleAddr = 0x46a75cu;
inline constexpr std::uint32_t kObjectHeaderArrayPtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kPlayerControlTableAddr = 0x4f655cu;
inline constexpr std::uint32_t kPlayerControlStride = 0x358u;
inline constexpr std::uint32_t kLocalCameraTableFlagAddr = 0x474c24u;
inline constexpr std::uint32_t kWorldUpVectorPtrAddr = 0x474d04u;
inline constexpr std::uint32_t kTransitionThresholdAddr = 0x46a0e4u;
inline constexpr std::uint32_t kMinZoomDistanceAddr = 0x46a0ccu;
inline constexpr std::uint32_t kPlayersArrayPtrAddr = 0x4f54f4u;
inline constexpr std::uint32_t kPlayerSlotStride = 0x21cu;
inline constexpr std::uint32_t kInputControllerTableAddr = 0x4f2a9cu;
inline constexpr std::uint32_t kInputOverrideFlagAddr = 0x4f2a89u;
inline constexpr std::uint32_t kInputOverrideStateAddr = 0x4f2bdcu;
inline constexpr std::uint32_t kInputSlotTableAddr = 0x4f2aacu;
inline constexpr std::uint32_t kInputSlotStride = 0x48u;
inline constexpr std::uint32_t kMpTransitionLimitAddr = 0x46a108u;
inline constexpr std::uint32_t kTransitionBiasAddr = 0x46a0d0u;

inline constexpr std::uint32_t kObjectTryLookupTarget = 0xbcdf0u;
inline constexpr std::uint32_t kReselectPrimaryTarget = 0x247090u;
inline constexpr std::uint32_t kSelectFallbackTarget = 0x247020u;
inline constexpr std::uint32_t kGetCameraFocusTarget = 0x172200u;
inline constexpr std::uint32_t kNormalizeVectorTarget = 0x30bd0u;
inline constexpr std::uint32_t kBuildOrbitBasisTarget = 0x11fa50u;
inline constexpr std::uint32_t kSubmitCameraTarget = 0x175380u;

struct DirectorCameraState {
    std::uint32_t fallback_pos[3];
    std::uint32_t focus_pos[3];
    std::uint32_t yaw_bits;
    std::uint32_t pitch_bits;
    std::uint32_t orbit_distance_bits;
    std::uint32_t fov_bits;
    std::uint32_t transition_timer_bits;
    std::uint32_t observer_player_handle;
    std::uint32_t pad_30;
    std::uint32_t target_object_handle;
    std::uint32_t hold_timer_bits;
    std::uint8_t transition_ticks;
    std::int8_t local_user_index;
    std::uint8_t pad_3e[2];
};
static_assert(offsetof(DirectorCameraState, focus_pos) == 0x0cu);
static_assert(offsetof(DirectorCameraState, yaw_bits) == 0x18u);
static_assert(offsetof(DirectorCameraState, pitch_bits) == 0x1cu);
static_assert(offsetof(DirectorCameraState, orbit_distance_bits) == 0x20u);
static_assert(offsetof(DirectorCameraState, fov_bits) == 0x24u);
static_assert(offsetof(DirectorCameraState, transition_timer_bits) == 0x28u);
static_assert(offsetof(DirectorCameraState, observer_player_handle) == 0x2cu);
static_assert(offsetof(DirectorCameraState, target_object_handle) == 0x34u);
static_assert(offsetof(DirectorCameraState, hold_timer_bits) == 0x38u);
static_assert(offsetof(DirectorCameraState, transition_ticks) == 0x3cu);
static_assert(offsetof(DirectorCameraState, local_user_index) == 0x3du);

struct CameraTargetOutput {
    std::uint32_t mode_flags;
    std::uint32_t position[3];
    std::uint32_t up_copy[3];
    std::uint32_t pad_1c[2];
    std::uint32_t distance_bits;
    std::uint32_t fov_bits;
    std::uint32_t forward[3];
    std::uint32_t up_axis[3];
    std::uint32_t world_up_copy[3];
    std::uint32_t pad_50[14];
    std::uint32_t blend_time_bits;
    std::uint8_t blend_mode;
    std::uint8_t pad_8d[2];
    std::uint8_t zoom_mode;
    std::uint32_t pad_90;
    std::uint32_t zero_94;
    std::uint32_t pad_98[2];
    std::uint32_t zero_a0;
};
static_assert(offsetof(CameraTargetOutput, mode_flags) == 0x00u);
static_assert(offsetof(CameraTargetOutput, position) == 0x04u);
static_assert(offsetof(CameraTargetOutput, up_copy) == 0x10u);
static_assert(offsetof(CameraTargetOutput, distance_bits) == 0x24u);
static_assert(offsetof(CameraTargetOutput, fov_bits) == 0x28u);
static_assert(offsetof(CameraTargetOutput, forward) == 0x2cu);
static_assert(offsetof(CameraTargetOutput, up_axis) == 0x38u);
static_assert(offsetof(CameraTargetOutput, world_up_copy) == 0x44u);
static_assert(offsetof(CameraTargetOutput, blend_time_bits) == 0x88u);
static_assert(offsetof(CameraTargetOutput, blend_mode) == 0x8cu);
static_assert(offsetof(CameraTargetOutput, zoom_mode) == 0x8fu);
static_assert(offsetof(CameraTargetOutput, zero_94) == 0x94u);
static_assert(offsetof(CameraTargetOutput, zero_a0) == 0xa0u);

namespace vehicle_director_update_camera {

enum class Access : unsigned {
    arg_state_r,
    state_target_r,
    local_reset_init_w,
    state_target_clear_w,
    state_target_check1_r,
    state_target_check2_r,
    engine_globals_ptr_r,
    engine_mode_r,
    state_target_fallback_w,
    state_target_live_r,
    half_scale_r,
    obj_array_ptr_r,
    obj_array_data_r,
    obj_datum_ptr_r,
    obj_node_offset_r,
    arg_out_live_r,
    obj_pos_x_r,
    out_pos_x_live_w,
    obj_pos_y_r,
    out_pos_y_live_w,
    obj_pos_z_r,
    out_pos_z_live_w,
    unit_type_r,
    unit_flags_r,
    state_ticks_guard_r,
    time_globals_1_r,
    tick_rate_1_r,
    spill_f1_w,
    spill_f1_r,
    spill_i1_w,
    state_ticks_inc_r,
    spill_i1_r,
    state_ticks_inc_w,
    time_globals_2_r,
    tick_rate_2_r,
    spill_f2_w,
    spill_f2_r,
    spill_i2_w,
    state_ticks_eq_r,
    spill_i2_r,
    state_user_focus_r,
    focus_x_r,
    state_focus_x_w,
    focus_y_r,
    state_focus_y_w,
    focus_z_r,
    state_focus_z_w,
    time_globals_3_r,
    tick_rate_3_r,
    spill_f3_w,
    spill_f3_r,
    spill_i3_w,
    state_ticks_orbit_r,
    spill_i3_r,
    state_user_ctrl_r,
    local_ctrl_flag_r,
    out_pos_x_r,
    state_focus_x_r,
    ctrl_up_x_r,
    delta_x_w,
    out_pos_y_r,
    state_focus_y_r,
    ctrl_up_x_copy_w,
    ctrl_up_y_r,
    ctrl_up_z_r,
    delta_y_w,
    out_pos_z_r,
    state_focus_z_r,
    ctrl_up_y_copy_w,
    ctrl_up_z_copy_w,
    delta_z_w,
    delta_x_norm_r,
    ctrl_up_y_norm_r,
    ctrl_up_x_norm_r,
    out_dist_track_w,
    ctrl_up_z_norm_r,
    out_fwd_x_w,
    delta_y_norm_r,
    out_fwd_y_w,
    delta_z_norm_r,
    out_fwd_z_w,
    cross_fwd_z_1_r,
    cross_fwd_y_1_r,
    cross_fwd_x_1_r,
    cross_fwd_z_2_r,
    cross_fwd_y_2_r,
    cross_fwd_x_2_r,
    cross_fwd_y_3_r,
    cross_fwd_x_3_r,
    cross_fwd_z_3_r,
    cross_fwd_z_4_r,
    cross_fwd_x_4_r,
    cross_fwd_y_4_r,
    out_up_x_w,
    out_up_y_w,
    out_up_z_w,
    state_fov_track_r,
    world_up_ptr_track_r,
    out_fov_track_w,
    wup_track_1_x_r,
    out_upcopy_track_x_w,
    wup_track_1_y_r,
    out_upcopy_track_y_w,
    wup_track_1_z_r,
    out_upcopy_track_z_w,
    wup_track_2_x_r,
    out_wupcopy_track_x_w,
    wup_track_2_y_r,
    out_wupcopy_track_y_w,
    wup_track_2_z_r,
    out_wupcopy_track_z_w,
    out_mode_track_w,
    out_blend_track_w,
    arg_out_null_obj_r,
    fb_null_x_r,
    state_ticks_zero_w,
    out_pos_null_x_w,
    fb_null_y_r,
    out_pos_null_y_w,
    fb_null_z_r,
    out_pos_null_z_w,
    arg_out_invalid_r,
    fb_inv_x_r,
    out_pos_inv_x_w,
    fb_inv_y_r,
    out_pos_inv_y_w,
    fb_inv_z_r,
    out_pos_inv_z_w,
    state_orbit_dist_r,
    out_dist_orbit_w,
    state_pitch_cos_r,
    state_yaw_cos_r,
    out_fwd_orbit_x_w,
    state_yaw_sin_r,
    out_fwd_orbit_y_w,
    state_pitch_sin_r,
    out_fwd_orbit_z_w,
    state_fov_orbit_r,
    world_up_ptr_orbit_r,
    out_fov_orbit_w,
    wup_orbit_1_x_r,
    out_upcopy_orbit_x_w,
    wup_orbit_1_y_r,
    out_upcopy_orbit_y_w,
    wup_orbit_1_z_r,
    out_upcopy_orbit_z_w,
    wup_orbit_2_x_r,
    out_wupcopy_orbit_x_w,
    wup_orbit_2_y_r,
    out_wupcopy_orbit_y_w,
    wup_orbit_2_z_r,
    out_wupcopy_orbit_z_w,
    out_mode_orbit_w,
    state_trans_cmp_r,
    state_trans_load_r,
    out_blend_orbit_w,
    trans_thresh_r,
    out_zero_94_w,
    out_blend_mode_w,
    state_trans_zoom_r,
    min_zoom_dist_r,
    out_dist_zoom_w,
    out_zero_a0_w,
    out_zoom_mode_w,
    arg_frame_ctx_r,
    state_trans_dec_r,
    frame_dt_1_r,
    state_trans_dec_w,
    state_hold_dec_r,
    frame_dt_2_r,
    state_hold_re_r,
    frame_dt_3_r,
    state_obs_player_r,
    state_hold_w,
    players_ptr_r,
    players_data_r,
    player_ctrl_idx_r,
    input_ctrl_entry_r,
    input_override_flag_r,
    input_slot_state_r,
    engine_globals_2_ptr_r,
    engine_mode_2_r,
    mp_trans_limit_r,
    trans_bias_r,
    local_reset_flag_r,
    time_globals_end_r,
    time_active_r,
    time_paused_r,
};

enum class Outcome : unsigned {
    tracked_target,
    orbit_valid_target,
    orbit_null_object,
    orbit_invalid_handle,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t state = memory.load32(Access::arg_state_r, adapter.esp_off(0x28u));
    const std::uint32_t initial_target = memory.load32(Access::state_target_r, state + offsetof(DirectorCameraState, target_object_handle));
    const bool has_initial_target = adapter.check_initial_target_and_push_edi(initial_target);
    memory.store8(Access::local_reset_init_w, adapter.esp_off(0xfu), 0u);

    if (has_initial_target) {
        if (!adapter.lookup_initial_target()) {
            memory.store32(Access::state_target_clear_w, state + offsetof(DirectorCameraState, target_object_handle), 0xffffffffu);
        }
    }

    const std::uint32_t check1 = memory.load32(Access::state_target_check1_r, state + offsetof(DirectorCameraState, target_object_handle));
    if (adapter.is_invalid_handle(check1)) {
        adapter.call_reselect_primary(0x24716bu, 0x247170u);
        const std::uint32_t check2 = memory.load32(Access::state_target_check2_r, state + offsetof(DirectorCameraState, target_object_handle));
        if (adapter.is_invalid_handle(check2)) {
            const std::uint32_t eg = memory.load32(Access::engine_globals_ptr_r, kGameEngineGlobalsPtrAddr);
            const std::uint32_t mode = memory.load32(Access::engine_mode_r, eg + 8u);
            if (adapter.is_mode_two(mode)) {
                adapter.call_reselect_primary(0x247180u, 0x247185u);
            } else {
                const std::uint32_t fb = adapter.call_select_fallback();
                memory.store32(Access::state_target_fallback_w, state + offsetof(DirectorCameraState, target_object_handle), fb);
            }
        }
    }

    const std::uint32_t live_target = memory.load32(Access::state_target_live_r, state + offsetof(DirectorCameraState, target_object_handle));
    const bool target_is_invalid = adapter.compare_live_target(live_target);
    const std::uint32_t half_scale = memory.load32(Access::half_scale_r, kHalfSecondScaleAddr);
    adapter.load_half_scale_and_push_ebp(half_scale);

    std::uint32_t out = 0u;
    std::uint32_t pos_ptr = 0u;
    Outcome outcome = Outcome::orbit_valid_target;
    bool did_track = false;

    if (target_is_invalid) {
        outcome = Outcome::orbit_invalid_handle;
        out = memory.load32(Access::arg_out_invalid_r, adapter.esp_off(0x38u));
        pos_ptr = adapter.set_fallback_copy_invalid(out, state);
        const std::uint32_t x = memory.load32(Access::fb_inv_x_r, state + 0u);
        memory.store32(Access::out_pos_inv_x_w, pos_ptr + 0u, x);
        const std::uint32_t y = memory.load32(Access::fb_inv_y_r, state + 4u);
        memory.store32(Access::out_pos_inv_y_w, pos_ptr + 4u, y);
        const std::uint32_t z = memory.load32(Access::fb_inv_z_r, state + 8u);
        memory.store32(Access::out_pos_inv_z_w, pos_ptr + 8u, z);
    } else {
        const std::uint32_t obj_ptr = adapter.lookup_live_target(live_target);
        if (obj_ptr == 0u) {
            outcome = Outcome::orbit_null_object;
            out = memory.load32(Access::arg_out_null_obj_r, adapter.esp_off(0x38u));
            pos_ptr = adapter.set_fallback_copy_null(out, state);
            const std::uint32_t x = memory.load32(Access::fb_null_x_r, state + 0u);
            memory.store8(Access::state_ticks_zero_w, state + offsetof(DirectorCameraState, transition_ticks), 0u);
            memory.store32(Access::out_pos_null_x_w, pos_ptr + 0u, x);
            const std::uint32_t y = memory.load32(Access::fb_null_y_r, state + 4u);
            memory.store32(Access::out_pos_null_y_w, pos_ptr + 4u, y);
            const std::uint32_t z = memory.load32(Access::fb_null_z_r, state + 8u);
            memory.store32(Access::out_pos_null_z_w, pos_ptr + 8u, z);
        } else {
            const std::uint32_t obj_hdr = memory.load32(Access::obj_array_ptr_r, kObjectHeaderArrayPtrAddr);
            const std::uint32_t obj_data = memory.load32(Access::obj_array_data_r, obj_hdr + 0x44u);
            const std::uint32_t slot_off = adapter.compute_object_slot_offset(live_target);
            const std::uint32_t datum = memory.load32(Access::obj_datum_ptr_r, obj_data + slot_off + 8u);
            const std::uint32_t node_off = memory.load16(Access::obj_node_offset_r, datum + 0x116u);
            out = memory.load32(Access::arg_out_live_r, adapter.esp_off(0x38u));
            const std::uint32_t world_pos_src = adapter.compute_world_pos_src(datum, node_off);
            const std::uint32_t x = memory.load32(Access::obj_pos_x_r, world_pos_src + 0u);
            pos_ptr = adapter.set_live_pos_dst(out);
            memory.store32(Access::out_pos_x_live_w, pos_ptr + 0u, x);
            const std::uint32_t y = memory.load32(Access::obj_pos_y_r, world_pos_src + 4u);
            memory.store32(Access::out_pos_y_live_w, pos_ptr + 4u, y);
            const std::uint32_t z = memory.load32(Access::obj_pos_z_r, world_pos_src + 8u);
            memory.store32(Access::out_pos_z_live_w, pos_ptr + 8u, z);

            const std::uint8_t obj_type = memory.load8(Access::unit_type_r, obj_ptr + 0xaau);
            if (adapter.is_biped_or_unit_bit0(obj_type)) {
                const std::uint16_t uflags = memory.load16(Access::unit_flags_r, obj_ptr + 0x348u);
                bool run_inc = adapter.test_unit_flag_bit15(uflags);
                if (!run_inc) {
                    const std::uint8_t ticks = memory.load8(Access::state_ticks_guard_r, state + offsetof(DirectorCameraState, transition_ticks));
                    run_inc = adapter.is_ticks_nonzero(ticks);
                }
                if (run_inc) {
                    const std::uint32_t tg1 = memory.load32(Access::time_globals_1_r, kGameTimeGlobalsPtrAddr);
                    const std::uint16_t tr1 = memory.load16(Access::tick_rate_1_r, tg1 + 2u);
                    const std::uint32_t f1 = adapter.scale_tick_rate(tr1, 0x247225u);
                    memory.store32(Access::spill_f1_w, adapter.esp_off(0x38u), f1);
                    const std::uint32_t f1_read = memory.load32(Access::spill_f1_r, adapter.esp_off(0x38u));
                    const std::uint32_t i1 = adapter.fp_round_to_int(f1_read);
                    memory.store32(Access::spill_i1_w, adapter.esp_off(0x30u), i1);
                    const std::uint8_t ticks = memory.load8(Access::state_ticks_inc_r, state + offsetof(DirectorCameraState, transition_ticks));
                    const std::uint32_t lim = memory.load32(Access::spill_i1_r, adapter.esp_off(0x30u));
                    if (adapter.ticks_less_than(ticks, lim)) {
                        const std::uint8_t next_ticks = adapter.inc_ticks(ticks);
                        memory.store8(Access::state_ticks_inc_w, state + offsetof(DirectorCameraState, transition_ticks), next_ticks);
                    }
                }
                const std::uint32_t tg2 = memory.load32(Access::time_globals_2_r, kGameTimeGlobalsPtrAddr);
                const std::uint16_t tr2 = memory.load16(Access::tick_rate_2_r, tg2 + 2u);
                const std::uint32_t f2 = adapter.scale_tick_rate(tr2, 0x247257u);
                memory.store32(Access::spill_f2_w, adapter.esp_off(0x38u), f2);
                const std::uint32_t f2_read = memory.load32(Access::spill_f2_r, adapter.esp_off(0x38u));
                const std::uint32_t i2 = adapter.fp_round_to_int(f2_read);
                memory.store32(Access::spill_i2_w, adapter.esp_off(0x30u), i2);
                const std::uint8_t ticks2 = memory.load8(Access::state_ticks_eq_r, state + offsetof(DirectorCameraState, transition_ticks));
                const std::uint32_t lim2 = memory.load32(Access::spill_i2_r, adapter.esp_off(0x30u));
                if (adapter.ticks_equal(ticks2, lim2)) {
                    const std::uint8_t uidx = memory.load8(Access::state_user_focus_r, state + offsetof(DirectorCameraState, local_user_index));
                    const std::uint32_t focus_src = adapter.call_get_camera_focus(uidx);
                    const std::uint32_t fx = memory.load32(Access::focus_x_r, focus_src + 0u);
                    const std::uint32_t focus_dst = adapter.set_focus_dst(state);
                    memory.store32(Access::state_focus_x_w, focus_dst + 0u, fx);
                    const std::uint32_t fy = memory.load32(Access::focus_y_r, focus_src + 4u);
                    memory.store32(Access::state_focus_y_w, focus_dst + 4u, fy);
                    const std::uint32_t fz = memory.load32(Access::focus_z_r, focus_src + 8u);
                    memory.store32(Access::state_focus_z_w, focus_dst + 8u, fz);
                }
            }
            adapter.restore_ebx_neg1();
        }
    }

    // L247296: compare transition_ticks against round(tick_rate * half_scale)
    const std::uint32_t tg3 = memory.load32(Access::time_globals_3_r, kGameTimeGlobalsPtrAddr);
    const std::uint16_t tr3 = memory.load16(Access::tick_rate_3_r, tg3 + 2u);
    const std::uint32_t f3 = adapter.scale_tick_rate_3(tr3);
    memory.store32(Access::spill_f3_w, adapter.esp_off(0x38u), f3);
    const std::uint32_t f3_read = memory.load32(Access::spill_f3_r, adapter.esp_off(0x38u));
    const std::uint32_t i3 = adapter.fp_round_to_int(f3_read);
    memory.store32(Access::spill_i3_w, adapter.esp_off(0x30u), i3);
    const std::uint8_t ticks3 = memory.load8(Access::state_ticks_orbit_r, state + offsetof(DirectorCameraState, transition_ticks));
    const std::uint32_t lim3 = memory.load32(Access::spill_i3_r, adapter.esp_off(0x30u));

    if (adapter.ticks_equal_orbit(ticks3, lim3)) {
        did_track = true;
        outcome = Outcome::tracked_target;
        const std::uint8_t uidx = memory.load8(Access::state_user_ctrl_r, state + offsetof(DirectorCameraState, local_user_index));
        std::uint32_t ctrl_base = adapter.init_ctrl_base_and_check(uidx);
        if (ctrl_base != 0u) {
            const std::uint16_t tbl_flag = memory.load16(Access::local_ctrl_flag_r, kLocalCameraTableFlagAddr);
            ctrl_base = adapter.resolve_player_ctrl(uidx, tbl_flag);
        }
        const std::uint32_t px = memory.load32(Access::out_pos_x_r, pos_ptr + 0u);
        const std::uint32_t fx = memory.load32(Access::state_focus_x_r, state + offsetof(DirectorCameraState, focus_pos));
        const std::uint32_t dx_bits = adapter.sub_f32_to_xmm0(px, fx);
        const std::uint32_t ctrl_up = adapter.advance_ctrl_up(ctrl_base);
        const std::uint32_t upx = memory.load32(Access::ctrl_up_x_r, ctrl_up + 0u);
        memory.store32(Access::delta_x_w, adapter.esp_off(0x14u), dx_bits);

        const std::uint32_t py = memory.load32(Access::out_pos_y_r, pos_ptr + 4u);
        const std::uint32_t fy = memory.load32(Access::state_focus_y_r, state + offsetof(DirectorCameraState, focus_pos) + 4u);
        const std::uint32_t dy_bits = adapter.sub_f32_to_xmm0(py, fy);
        memory.store32(Access::ctrl_up_x_copy_w, adapter.esp_off(0x20u), upx);
        const std::uint32_t upy = memory.load32(Access::ctrl_up_y_r, ctrl_up + 4u);
        const std::uint32_t upz = memory.load32(Access::ctrl_up_z_r, ctrl_up + 8u);
        memory.store32(Access::delta_y_w, adapter.esp_off(0x18u), dy_bits);

        const std::uint32_t pz = memory.load32(Access::out_pos_z_r, pos_ptr + 8u);
        const std::uint32_t fz = memory.load32(Access::state_focus_z_r, state + offsetof(DirectorCameraState, focus_pos) + 8u);
        const std::uint32_t dz_bits = adapter.sub_f32_to_xmm0(pz, fz);
        memory.store32(Access::ctrl_up_y_copy_w, adapter.esp_off(0x24u), upy);
        adapter.set_eax_delta();
        memory.store32(Access::ctrl_up_z_copy_w, adapter.esp_off(0x28u), upz);
        memory.store32(Access::delta_z_w, adapter.esp_off(0x1cu), dz_bits);

        adapter.call_normalize(0x24732eu, 0x247333u);

        const std::uint32_t ndx = memory.load32(Access::delta_x_norm_r, adapter.esp_off(0x14u));
        const std::uint32_t cupy = memory.load32(Access::ctrl_up_y_norm_r, adapter.esp_off(0x24u));
        const std::uint32_t cupx = memory.load32(Access::ctrl_up_x_norm_r, adapter.esp_off(0x20u));
        const std::uint32_t fwd_ptr = adapter.prepare_track_forward(out, cupy, cupx);
        memory.store32(Access::out_dist_track_w, out + offsetof(CameraTargetOutput, distance_bits), adapter.xmm0_bits());
        const std::uint32_t cupz = memory.load32(Access::ctrl_up_z_norm_r, adapter.esp_off(0x28u));
        adapter.load_xmm0_and_copy_fwd_ptr(cupz, fwd_ptr);
        memory.store32(Access::out_fwd_x_w, fwd_ptr + 0u, ndx);
        const std::uint32_t ndy = memory.load32(Access::delta_y_norm_r, adapter.esp_off(0x18u));
        memory.store32(Access::out_fwd_y_w, fwd_ptr + 4u, ndy);
        const std::uint32_t ndz = memory.load32(Access::delta_z_norm_r, adapter.esp_off(0x1cu));
        memory.store32(Access::out_fwd_z_w, fwd_ptr + 8u, ndz);

        // Two cross products to orthogonalize camera up axis
        const std::uint32_t fz1 = memory.load32(Access::cross_fwd_z_1_r, fwd_ptr + 8u);
        const std::uint32_t fy1 = memory.load32(Access::cross_fwd_y_1_r, fwd_ptr + 4u);
        adapter.cross1_x(fz1, fy1);
        const std::uint32_t fx1 = memory.load32(Access::cross_fwd_x_1_r, fwd_ptr + 0u);
        const std::uint32_t fz2 = memory.load32(Access::cross_fwd_z_2_r, fwd_ptr + 8u);
        adapter.cross1_y(fx1, fz2);
        const std::uint32_t fy2 = memory.load32(Access::cross_fwd_y_2_r, fwd_ptr + 4u);
        const std::uint32_t fx2 = memory.load32(Access::cross_fwd_x_2_r, fwd_ptr + 0u);
        adapter.cross1_z(fy2, fx2);

        const std::uint32_t fy3 = memory.load32(Access::cross_fwd_y_3_r, fwd_ptr + 4u);
        const std::uint32_t fx3 = memory.load32(Access::cross_fwd_x_3_r, fwd_ptr + 0u);
        const std::uint32_t fz3 = memory.load32(Access::cross_fwd_z_3_r, fwd_ptr + 8u);
        adapter.cross2_z(fy3, fx3, fz3);
        const std::uint32_t fz4 = memory.load32(Access::cross_fwd_z_4_r, fwd_ptr + 8u);
        const std::uint32_t fx4 = memory.load32(Access::cross_fwd_x_4_r, fwd_ptr + 0u);
        const std::uint32_t fy4 = memory.load32(Access::cross_fwd_y_4_r, fwd_ptr + 4u);
        const std::uint32_t up_ptr = adapter.cross2_xy_and_addr(out, fz4, fx4, fy4);
        memory.store32(Access::out_up_x_w, up_ptr + 0u, adapter.xmm0_bits());
        memory.store32(Access::out_up_y_w, up_ptr + 4u, adapter.xmm4_bits());
        memory.store32(Access::out_up_z_w, up_ptr + 8u, adapter.xmm3_bits());

        adapter.call_normalize(0x2473e9u, 0x2473eeu);

        const std::uint32_t fov = memory.load32(Access::state_fov_track_r, state + offsetof(DirectorCameraState, fov_bits));
        const std::uint32_t wup_ptr = memory.load32(Access::world_up_ptr_track_r, kWorldUpVectorPtrAddr);
        memory.store32(Access::out_fov_track_w, out + offsetof(CameraTargetOutput, fov_bits), fov);
        const std::uint32_t up_dst = adapter.set_track_up_dst(out, wup_ptr);
        const std::uint32_t wx1 = memory.load32(Access::wup_track_1_x_r, wup_ptr + 0u);
        memory.store32(Access::out_upcopy_track_x_w, up_dst + 0u, wx1);
        const std::uint32_t wy1 = memory.load32(Access::wup_track_1_y_r, wup_ptr + 4u);
        memory.store32(Access::out_upcopy_track_y_w, up_dst + 4u, wy1);
        const std::uint32_t wz1 = memory.load32(Access::wup_track_1_z_r, wup_ptr + 8u);
        memory.store32(Access::out_upcopy_track_z_w, up_dst + 8u, wz1);

        const std::uint32_t wup_dst = adapter.set_track_wup_dst(out);
        const std::uint32_t wx2 = memory.load32(Access::wup_track_2_x_r, wup_ptr + 0u);
        memory.store32(Access::out_wupcopy_track_x_w, wup_dst + 0u, wx2);
        const std::uint32_t wy2 = memory.load32(Access::wup_track_2_y_r, wup_ptr + 4u);
        memory.store32(Access::out_wupcopy_track_y_w, wup_dst + 4u, wy2);
        const std::uint32_t wz2 = memory.load32(Access::wup_track_2_z_r, wup_ptr + 8u);
        memory.store32(Access::out_wupcopy_track_z_w, wup_dst + 8u, wz2);

        const std::uint32_t zero_bits = adapter.zero_xmm0();
        memory.store32(Access::out_mode_track_w, out + offsetof(CameraTargetOutput, mode_flags), 0x19u);
        memory.store32(Access::out_blend_track_w, out + offsetof(CameraTargetOutput, blend_time_bits), zero_bits);
    } else {
        // L24747b: Orbit camera around target using spherical (yaw, pitch) angles
        const std::uint32_t odist = memory.load32(Access::state_orbit_dist_r, state + offsetof(DirectorCameraState, orbit_distance_bits));
        memory.store32(Access::out_dist_orbit_w, out + offsetof(CameraTargetOutput, distance_bits), odist);
        const std::uint32_t pitch1 = memory.load32(Access::state_pitch_cos_r, state + offsetof(DirectorCameraState, pitch_bits));
        const std::uint32_t fwd_ptr = adapter.fp_push_fcos_pitch_and_ptrs(pitch1, out);
        const std::uint32_t yaw1 = memory.load32(Access::state_yaw_cos_r, state + offsetof(DirectorCameraState, yaw_bits));
        const std::uint32_t fx = adapter.fp_cos_mul_spill(yaw1);
        memory.store32(Access::out_fwd_orbit_x_w, fwd_ptr + 0u, fx);
        const std::uint32_t yaw2 = memory.load32(Access::state_yaw_sin_r, state + offsetof(DirectorCameraState, yaw_bits));
        const std::uint32_t fy = adapter.fp_sin_mul_spill_pop_cos(yaw2);
        memory.store32(Access::out_fwd_orbit_y_w, fwd_ptr + 4u, fy);
        const std::uint32_t pitch2 = memory.load32(Access::state_pitch_sin_r, state + offsetof(DirectorCameraState, pitch_bits));
        const std::uint32_t fz = adapter.fp_sin_spill_pitch(pitch2);
        memory.store32(Access::out_fwd_orbit_z_w, fwd_ptr + 8u, fz);

        adapter.call_build_orbit_basis();

        const std::uint32_t fov = memory.load32(Access::state_fov_orbit_r, state + offsetof(DirectorCameraState, fov_bits));
        const std::uint32_t wup_ptr = memory.load32(Access::world_up_ptr_orbit_r, kWorldUpVectorPtrAddr);
        adapter.zero_xmm0();
        memory.store32(Access::out_fov_orbit_w, out + offsetof(CameraTargetOutput, fov_bits), fov);
        const std::uint32_t up_dst = adapter.set_orbit_up_dst(out, wup_ptr);
        const std::uint32_t wx1 = memory.load32(Access::wup_orbit_1_x_r, wup_ptr + 0u);
        memory.store32(Access::out_upcopy_orbit_x_w, up_dst + 0u, wx1);
        const std::uint32_t wy1 = memory.load32(Access::wup_orbit_1_y_r, wup_ptr + 4u);
        memory.store32(Access::out_upcopy_orbit_y_w, up_dst + 4u, wy1);
        const std::uint32_t wz1 = memory.load32(Access::wup_orbit_1_z_r, wup_ptr + 8u);
        memory.store32(Access::out_upcopy_orbit_z_w, up_dst + 8u, wz1);

        const std::uint32_t wup_dst = adapter.set_orbit_wup_dst(out);
        const std::uint32_t wx2 = memory.load32(Access::wup_orbit_2_x_r, wup_ptr + 0u);
        memory.store32(Access::out_wupcopy_orbit_x_w, wup_dst + 0u, wx2);
        const std::uint32_t wy2 = memory.load32(Access::wup_orbit_2_y_r, wup_ptr + 4u);
        memory.store32(Access::out_wupcopy_orbit_y_w, wup_dst + 4u, wy2);
        const std::uint32_t wz2 = memory.load32(Access::wup_orbit_2_z_r, wup_ptr + 8u);
        memory.store32(Access::out_wupcopy_orbit_z_w, wup_dst + 8u, wz2);

        memory.store32(Access::out_mode_orbit_w, out + offsetof(CameraTargetOutput, mode_flags), 1u);
        const std::uint32_t trans_cmp = memory.load32(Access::state_trans_cmp_r, state + offsetof(DirectorCameraState, transition_timer_bits));
        if (adapter.should_load_orbit_blend(trans_cmp)) {
            const std::uint32_t trans_val = memory.load32(Access::state_trans_load_r, state + offsetof(DirectorCameraState, transition_timer_bits));
            adapter.set_xmm1_bits(trans_val);
        }
        memory.store32(Access::out_blend_orbit_w, out + offsetof(CameraTargetOutput, blend_time_bits), adapter.xmm1_bits());
    }

    // L247500: common epilogue — transition thresholds, timer updates, input override, submit
    const std::uint32_t thresh = memory.load32(Access::trans_thresh_r, kTransitionThresholdAddr);
    adapter.load_xmm2_and_cl3(thresh);
    memory.store32(Access::out_zero_94_w, out + offsetof(CameraTargetOutput, zero_94), adapter.xmm0_bits());
    memory.store8(Access::out_blend_mode_w, out + offsetof(CameraTargetOutput, blend_mode), 3u);
    const std::uint32_t trans_z = memory.load32(Access::state_trans_zoom_r, state + offsetof(DirectorCameraState, transition_timer_bits));
    if (adapter.check_zoom_threshold_and_pop_ebp(trans_z)) {
        const std::uint32_t min_z = memory.load32(Access::min_zoom_dist_r, kMinZoomDistanceAddr);
        adapter.set_xmm1_bits(min_z);
        memory.store32(Access::out_dist_zoom_w, out + offsetof(CameraTargetOutput, distance_bits), min_z);
        memory.store32(Access::out_zero_a0_w, out + offsetof(CameraTargetOutput, zero_a0), adapter.xmm0_bits());
        memory.store8(Access::out_zoom_mode_w, out + offsetof(CameraTargetOutput, zoom_mode), 3u);
    }

    const std::uint32_t frame_ctx = memory.load32(Access::arg_frame_ctx_r, adapter.esp_off(0x30u));
    const std::uint32_t t_before = memory.load32(Access::state_trans_dec_r, state + offsetof(DirectorCameraState, transition_timer_bits));
    const std::uint32_t dt1 = memory.load32(Access::frame_dt_1_r, frame_ctx + 8u);
    const std::uint32_t t_after = adapter.sub_f32_to_xmm1(t_before, dt1);
    memory.store32(Access::state_trans_dec_w, state + offsetof(DirectorCameraState, transition_timer_bits), t_after);

    const std::uint32_t h_before = memory.load32(Access::state_hold_dec_r, state + offsetof(DirectorCameraState, hold_timer_bits));
    const std::uint32_t dt2 = memory.load32(Access::frame_dt_2_r, frame_ctx + 8u);
    if (adapter.sub_and_clamp_hold_zero(h_before, dt2)) {
        const std::uint32_t h_re = memory.load32(Access::state_hold_re_r, state + offsetof(DirectorCameraState, hold_timer_bits));
        const std::uint32_t dt3 = memory.load32(Access::frame_dt_3_r, frame_ctx + 8u);
        adapter.sub_f32_to_xmm1(h_re, dt3);
    }

    const std::uint32_t obs_player = memory.load32(Access::state_obs_player_r, state + offsetof(DirectorCameraState, observer_player_handle));
    const bool has_obs_player = adapter.compare_obs_player(obs_player);
    memory.store32(Access::state_hold_w, state + offsetof(DirectorCameraState, hold_timer_bits), adapter.xmm1_bits());

    bool trigger_reselect = false;
    bool set_override_true = false;
    if (has_obs_player) {
        const std::uint32_t players_hdr = memory.load32(Access::players_ptr_r, kPlayersArrayPtrAddr);
        const std::uint32_t players_data = memory.load32(Access::players_data_r, players_hdr + 0x44u);
        const std::uint32_t p_off = adapter.compute_player_offset(obs_player);
        const std::uint32_t ctrl_idx = memory.load32(Access::player_ctrl_idx_r, players_data + p_off + 0x24u);
        if (adapter.has_valid_ctrl_idx(p_off, players_data, ctrl_idx)) {
            const std::uint32_t sx_idx = adapter.sign_extend_ctrl_idx(ctrl_idx);
            const std::uint32_t ctrl_entry = memory.load32(Access::input_ctrl_entry_r, kInputControllerTableAddr + sx_idx * 4u);
            if (adapter.is_nonzero_u32(ctrl_entry)) {
                const std::uint8_t ov_flag = memory.load8(Access::input_override_flag_r, kInputOverrideFlagAddr);
                const std::uint32_t input_slot = adapter.resolve_input_slot(ov_flag, sx_idx);
                if (input_slot != 0u) {
                    const std::uint8_t slot_st = memory.load8(Access::input_slot_state_r, input_slot + 0x10u);
                    if (adapter.is_input_state_one(slot_st)) {
                        const std::uint32_t eg2 = memory.load32(Access::engine_globals_2_ptr_r, kGameEngineGlobalsPtrAddr);
                        const std::uint32_t mode2 = memory.load32(Access::engine_mode_2_r, eg2 + 8u);
                        if (adapter.is_mode_two(mode2)) {
                            const std::uint32_t mp_lim = memory.load32(Access::mp_trans_limit_r, kMpTransitionLimitAddr);
                            adapter.set_xmm2_bits(mp_lim);
                        }
                        const std::uint32_t bias = memory.load32(Access::trans_bias_r, kTransitionBiasAddr);
                        set_override_true = adapter.check_override_timeout(bias);
                    }
                }
            }
        }
    }

    if (!set_override_true) {
        const std::uint8_t local_rf = memory.load8(Access::local_reset_flag_r, adapter.esp_off(0xfu));
        adapter.load_cl_u8(local_rf);
    }

    if (adapter.is_hold_expired()) {
        const std::uint32_t tg_end = memory.load32(Access::time_globals_end_r, kGameTimeGlobalsPtrAddr);
        const std::uint8_t active = memory.load8(Access::time_active_r, tg_end + 0u);
        if (adapter.is_zero_u8(active)) {
            trigger_reselect = true;
        } else {
            const std::uint8_t paused = memory.load8(Access::time_paused_r, tg_end + 1u);
            if (adapter.is_zero_u8_test(paused)) {
                trigger_reselect = true;
            }
        }
    }
    if (!trigger_reselect) {
        trigger_reselect = adapter.test_cl_nonzero();
    }
    if (trigger_reselect) {
        adapter.call_reselect_primary(0x247618u, 0x24761du);
    }

    adapter.submit_and_return(out);
    (void)did_track;
    return outcome;
}

} // namespace vehicle_director_update_camera
} // namespace halo2::native_vehicle_director_update_camera
