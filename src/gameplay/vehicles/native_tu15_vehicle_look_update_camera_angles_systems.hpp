#pragma once
// Pure native domain logic for vehicle camera look yaw/pitch update (18A300).
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_look_update_camera_angles {

inline constexpr std::uint32_t kPlayerLookTablePtrAddr = 0x4f9b54u;
inline constexpr std::uint32_t kPlayerLookStride = 0x94u;
inline constexpr std::uint32_t kDefaultPitchMinAddr = 0x46a588u;
inline constexpr std::uint32_t kDefaultPitchMaxAddr = 0x46a58cu;
inline constexpr std::uint32_t kGlobalsPtrAddr = 0x4ecc1cu;
inline constexpr std::uint32_t kObjectHeaderArrayPtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kPiAddr = 0x5564c8u;
inline constexpr std::uint32_t kTwoPiAltAddr = 0x5564c4u;
inline constexpr std::uint32_t kTwoPiAddr = 0x44923cu;
inline constexpr std::uint32_t kMinSpeedThresholdAddr = 0x46a16cu;
inline constexpr std::uint32_t kLevelingElevationRadAddr = 0x46a0f0u;
inline constexpr std::uint32_t kOneFloatAddr = 0x41c4ccu;
inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kPitchAccelScaleAddr = 0x46a7d4u;
inline constexpr std::uint32_t kPitchAutoReturnRateAddr = 0x46a7f0u;
inline constexpr std::uint32_t kPitchClampStepNegAddr = 0x46a98cu;
inline constexpr std::uint32_t kPitchClampStepPosAddr = 0x46a988u;

inline constexpr std::uint32_t kQuerySeatCameraTarget = 0x189fd0u;
inline constexpr std::uint32_t kGetObjectOrientationTarget = 0xbad60u;
inline constexpr std::uint32_t kDotProduct3dTarget = 0x11f7e0u;

struct PlayerLookState {
    std::uint32_t pad_00[4];
    std::uint32_t yaw_bits;
    std::uint32_t pitch_bits;
    std::uint32_t pad_18[6];
    std::uint8_t auto_level_active;
    std::uint8_t pad_31[0x4fu];
    std::uint32_t pitch_min_bits;
    std::uint32_t pitch_max_bits;
};
static_assert(offsetof(PlayerLookState, yaw_bits) == 0x10u);
static_assert(offsetof(PlayerLookState, pitch_bits) == 0x14u);
static_assert(offsetof(PlayerLookState, auto_level_active) == 0x30u);
static_assert(offsetof(PlayerLookState, pitch_min_bits) == 0x80u);
static_assert(offsetof(PlayerLookState, pitch_max_bits) == 0x84u);

struct SeatCameraQuery {
    std::uint32_t vehicle_object_handle;
    std::int16_t seat_index;
    std::uint16_t pad_06;
    std::uint32_t seat_camera_ptr;
};
static_assert(offsetof(SeatCameraQuery, vehicle_object_handle) == 0x00u);
static_assert(offsetof(SeatCameraQuery, seat_index) == 0x04u);
static_assert(offsetof(SeatCameraQuery, seat_camera_ptr) == 0x08u);

struct SeatCameraParams {
    std::uint32_t pad_00[2];
    std::uint32_t auto_level_pitch_bits;
    std::uint32_t min_pitch_bits;
    std::uint32_t max_pitch_bits;
};
static_assert(offsetof(SeatCameraParams, auto_level_pitch_bits) == 0x08u);
static_assert(offsetof(SeatCameraParams, min_pitch_bits) == 0x0cu);
static_assert(offsetof(SeatCameraParams, max_pitch_bits) == 0x10u);

namespace vehicle_look_update_camera_angles {

enum class Access : unsigned {
    look_table_ptr_r,
    default_pitch_min_r,
    globals_ptr_r,
    globals_config_ptr_r,
    local_min_init_w,
    default_pitch_max_r,
    local_cfg_ptr_w,
    local_max_init_w,
    look_yaw_1_r,
    seat_index_1_r,
    arg_delta_yaw_r,
    obj_hdr_ptr_r,
    look_yaw_1_w,
    seat_veh_handle_r,
    obj_data_1_r,
    obj_datum_1_r,
    obj_tag_handle_r,
    tag_table_ptr_r,
    tag_def_ptr_r,
    seat_block_ptr_r,
    seat_yaw_min_check_r,
    seat_yaw_max_check_r,
    seat_node_index_r,
    orient_fwd_y_r,
    orient_fwd_x_r,
    seat_yaw_min_r,
    seat_yaw_max_r,
    pi_const_r,
    two_pi_alt_r,
    local_yaw_atan_w,
    local_yaw_atan_r,
    look_yaw_diff_r,
    local_span_w,
    local_hi_diff_w,
    local_hi_diff_sub_w,
    local_hi_diff_add_w,
    look_yaw_lo_r,
    local_lo_diff_w,
    local_lo_diff_sub_w,
    local_lo_diff_add_w,
    two_pi_seat_r,
    local_span_reload_r,
    local_lo_abs_r,
    local_hi_abs_r,
    look_yaw_clamp_lo_w,
    look_yaw_clamp_hi_w,
    two_pi_unseated_r,
    two_pi_no_yaw_clamp_r,
    look_yaw_wrap_neg_cmp_r,
    look_yaw_wrap_neg_load_r,
    look_yaw_wrap_neg_w,
    look_yaw_wrap_pos_r,
    look_yaw_wrap_pos_w,
    seat_params_ptr_r,
    seat_veh_handle_2_r,
    seat_p_max_check_r,
    seat_p_auto_r,
    obj_data_2_r,
    obj_datum_2_r,
    local_auto_pitch_w,
    seat_p_min_check_r,
    seat_index_2_r,
    seat_p_min_copy_r,
    local_min_copy_w,
    seat_p_max_copy_r,
    local_max_copy_w,
    veh_vel_z_check_r,
    min_speed_thresh_r,
    look_yaw_heading_r,
    level_elev_cos_r,
    local_dir_x_w,
    local_dir_y_w,
    level_elev_sin_r,
    local_dir_z_w,
    one_const_r,
    local_min_adj_r,
    local_min_adj_w,
    local_max_adj_r,
    local_max_adj_w,
    local_auto_adj_r,
    local_auto_adj_w,
    clamp_pitch_min_r,
    local_min_clamp_r,
    clamp_pitch_max_r,
    local_min_clamp_lo_w,
    local_min_clamp_hi_w,
    local_max_clamp_r,
    local_max_clamp_lo_w,
    local_max_clamp_hi_w,
    look_auto_flag_r,
    look_pitch_1_r,
    time_globals_ptr_r,
    local_auto_sub_r,
    look_pitch_diff_r,
    pitch_accel_scale_r,
    local_auto_scale_w,
    veh_vel_z_r,
    veh_vel_y_r,
    veh_vel_x_r,
    time_dt_r,
    local_speed_dt_w,
    local_speed_dt_1_r,
    local_auto_scale_1_r,
    pitch_auto_rate_r,
    local_cfg_ptr_r,
    cfg_pitch_rate_r,
    local_speed_dt_2_r,
    local_auto_scale_2_r,
    look_pitch_add_r,
    look_pitch_auto_w,
    local_min_smooth_r,
    look_pmin_sub_r,
    step_neg_r,
    step_pos_r,
    look_pmin_add_r,
    local_max_smooth_r,
    look_pmin_w,
    look_pmax_sub_r,
    look_pmax_add_r,
    look_pmax_w,
    look_pitch_final_r,
    arg_delta_pitch_r,
    look_pmin_final_r,
    look_pitch_preclamp_w,
    look_pitch_clamp_lo_w,
    look_pmax_final_r,
    look_pmax_reload_r,
    look_pitch_clamp_hi_w,
};

enum class Outcome : unsigned {
    unseated,
    seated_no_yaw_clamp,
    seated_yaw_clamped_or_auto,
    seated_full_auto_level,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t look_table = memory.load32(Access::look_table_ptr_r, kPlayerLookTablePtrAddr);
    const std::uint32_t def_pmin = memory.load32(Access::default_pitch_min_r, kDefaultPitchMinAddr);
    const std::uint32_t look = adapter.compute_look_and_push(look_table, def_pmin);
    const std::uint32_t globals = memory.load32(Access::globals_ptr_r, kGlobalsPtrAddr);
    const std::uint32_t cfg_ptr = memory.load32(Access::globals_config_ptr_r, globals + 0xf4u);
    memory.store32(Access::local_min_init_w, adapter.esp_off(0x14u), adapter.xmm0_bits());
    const std::uint32_t def_pmax = memory.load32(Access::default_pitch_max_r, kDefaultPitchMaxAddr);
    adapter.prepare_query_call(def_pmax);
    memory.store32(Access::local_cfg_ptr_w, adapter.esp_off(0x28u), cfg_ptr);
    memory.store32(Access::local_max_init_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
    adapter.call_query_seat_camera();

    const std::uint32_t yaw0 = memory.load32(Access::look_yaw_1_r, look + offsetof(PlayerLookState, yaw_bits));
    const std::uint16_t seat_idx = memory.load16(Access::seat_index_1_r, adapter.esp_off(0x30u));
    const bool is_unseated = adapter.check_seat_unseated(seat_idx);
    const std::uint32_t dyaw = memory.load32(Access::arg_delta_yaw_r, adapter.esp_off(0xb8u));
    const std::uint32_t yaw1 = adapter.add_yaw_and_zero_xmm1(yaw0, dyaw);
    const std::uint32_t obj_hdr = memory.load32(Access::obj_hdr_ptr_r, kObjectHeaderArrayPtrAddr);
    memory.store32(Access::look_yaw_1_w, look + offsetof(PlayerLookState, yaw_bits), yaw1);

    Outcome outcome = Outcome::unseated;
    if (is_unseated) {
        const std::uint32_t two_pi = memory.load32(Access::two_pi_unseated_r, kTwoPiAddr);
        adapter.set_xmm3_bits(two_pi);
    } else {
        const std::uint32_t veh_handle = memory.load32(Access::seat_veh_handle_r, adapter.esp_off(0x2cu));
        const std::uint32_t obj_data = memory.load32(Access::obj_data_1_r, obj_hdr + 0x44u);
        const std::uint32_t obj_slot = adapter.compute_obj_slot(veh_handle);
        const std::uint32_t obj_datum = memory.load32(Access::obj_datum_1_r, obj_data + obj_slot + 8u);
        const std::uint32_t tag_h = memory.load32(Access::obj_tag_handle_r, obj_datum + 0u);
        const std::uint32_t tag_tbl = memory.load32(Access::tag_table_ptr_r, kTagInstancesPtrAddr);
        const std::uint32_t tag_off = adapter.compute_tag_off(tag_h);
        const std::uint32_t tag_def = memory.load32(Access::tag_def_ptr_r, tag_tbl + tag_off + 8u);
        const std::uint32_t seat_off = adapter.compute_seat_off_and_push_ebx(seat_idx);
        const std::uint32_t seat_blk = memory.load32(Access::seat_block_ptr_r, tag_def + 0x1ccu);
        const std::uint32_t yaw_min_chk = memory.load32(Access::seat_yaw_min_check_r, seat_blk + seat_off + 0x88u);
        const std::uint32_t seat_ptr = adapter.add_seat_ptr(seat_off, seat_blk);

        bool do_yaw_clamp = adapter.is_nonzero_f32_against_xmm1(yaw_min_chk);
        if (!do_yaw_clamp) {
            const std::uint32_t yaw_max_chk = memory.load32(Access::seat_yaw_max_check_r, seat_ptr + 0x8cu);
            do_yaw_clamp = adapter.is_nonzero_f32_against_xmm1(yaw_max_chk);
        }

        if (!do_yaw_clamp) {
            outcome = Outcome::seated_no_yaw_clamp;
            const std::uint32_t two_pi = memory.load32(Access::two_pi_no_yaw_clamp_r, kTwoPiAddr);
            adapter.set_xmm3_bits(two_pi);
        } else {
            outcome = Outcome::seated_yaw_clamped_or_auto;
            const std::uint32_t node_idx = memory.load32(Access::seat_node_index_r, seat_ptr + 8u);
            adapter.call_get_orientation(node_idx, veh_handle);

            const std::uint32_t fy = memory.load32(Access::orient_fwd_y_r, adapter.esp_off(0x88u));
            const std::uint32_t fx = memory.load32(Access::orient_fwd_x_r, adapter.esp_off(0x84u));
            const std::uint32_t ymin = memory.load32(Access::seat_yaw_min_r, seat_ptr + 0x88u);
            const std::uint32_t ymax = memory.load32(Access::seat_yaw_max_r, seat_ptr + 0x8cu);
            const std::uint32_t pi_bits = memory.load32(Access::pi_const_r, kPiAddr);
            const std::uint32_t tpi_bits = memory.load32(Access::two_pi_alt_r, kTwoPiAltAddr);
            const std::uint32_t atan_bits = adapter.compute_fpatan_and_load_bounds(fy, fx, ymin, ymax, pi_bits, tpi_bits);
            memory.store32(Access::local_yaw_atan_w, adapter.esp_off(0x20u), atan_bits);
            const std::uint32_t base_yaw = memory.load32(Access::local_yaw_atan_r, adapter.esp_off(0x20u));
            adapter.compute_yaw_span(base_yaw);

            const std::uint32_t cur_yaw = memory.load32(Access::look_yaw_diff_r, look + offsetof(PlayerLookState, yaw_bits));
            const bool hi_ge_pi = adapter.prepare_hi_diff(cur_yaw);
            memory.store32(Access::local_span_w, adapter.esp_off(0x20u), adapter.xmm0_bits());
            memory.store32(Access::local_hi_diff_w, adapter.esp_off(0x1cu), adapter.xmm1_bits());
            if (hi_ge_pi) {
                memory.store32(Access::local_hi_diff_sub_w, adapter.esp_off(0x1cu), adapter.sub_hi_diff_2pi());
            }
            if (adapter.hi_diff_le_neg_pi()) {
                memory.store32(Access::local_hi_diff_add_w, adapter.esp_off(0x1cu), adapter.add_hi_diff_2pi());
            }

            const std::uint32_t cur_yaw2 = memory.load32(Access::look_yaw_lo_r, look + offsetof(PlayerLookState, yaw_bits));
            const bool lo_ge_pi = adapter.prepare_lo_diff(cur_yaw2);
            memory.store32(Access::local_lo_diff_w, adapter.esp_off(0x10u), adapter.xmm2_bits());
            if (lo_ge_pi) {
                memory.store32(Access::local_lo_diff_sub_w, adapter.esp_off(0x10u), adapter.sub_lo_diff_2pi());
            }
            if (adapter.lo_diff_le_neg_pi()) {
                memory.store32(Access::local_lo_diff_add_w, adapter.esp_off(0x10u), adapter.add_lo_diff_2pi());
            }

            const std::uint32_t two_pi = memory.load32(Access::two_pi_seat_r, kTwoPiAddr);
            if (adapter.should_reload_span(two_pi)) {
                const std::uint32_t sp = memory.load32(Access::local_span_reload_r, adapter.esp_off(0x20u));
                adapter.set_xmm0_bits(sp);
            }
            if (adapter.is_yaw_within_arc()) {
                adapter.zero_xmm1();
            } else {
                const std::uint32_t lo_b = memory.load32(Access::local_lo_abs_r, adapter.esp_off(0x10u));
                const std::uint32_t hi_b = memory.load32(Access::local_hi_abs_r, adapter.esp_off(0x1cu));
                if (adapter.compare_abs_lo_gt_hi(lo_b, hi_b)) {
                    memory.store32(Access::look_yaw_clamp_lo_w, look + offsetof(PlayerLookState, yaw_bits), adapter.xmm6_bits());
                } else {
                    memory.store32(Access::look_yaw_clamp_hi_w, look + offsetof(PlayerLookState, yaw_bits), adapter.xmm5_bits());
                }
            }
        }
        adapter.pop_ebx();
    }

    // L18a51d: Wrap yaw into [0, 2pi]
    const std::uint32_t yaw_chk_neg = memory.load32(Access::look_yaw_wrap_neg_cmp_r, look + offsetof(PlayerLookState, yaw_bits));
    if (adapter.is_yaw_negative(yaw_chk_neg)) {
        const std::uint32_t yneg = memory.load32(Access::look_yaw_wrap_neg_load_r, look + offsetof(PlayerLookState, yaw_bits));
        const std::uint32_t wrapped = adapter.wrap_yaw_up(yneg);
        memory.store32(Access::look_yaw_wrap_neg_w, look + offsetof(PlayerLookState, yaw_bits), wrapped);
    }
    const std::uint32_t yaw_chk_pos = memory.load32(Access::look_yaw_wrap_pos_r, look + offsetof(PlayerLookState, yaw_bits));
    if (adapter.is_yaw_above_two_pi(yaw_chk_pos)) {
        const std::uint32_t wrapped = adapter.wrap_yaw_down();
        memory.store32(Access::look_yaw_wrap_pos_w, look + offsetof(PlayerLookState, yaw_bits), wrapped);
    }

    // L18a565: Seat camera pitch bounds + velocity auto-leveling
    const std::uint32_t seat_params = memory.load32(Access::seat_params_ptr_r, adapter.esp_off(0x34u));
    if (adapter.is_nonzero_u32(seat_params)) {
        const std::uint32_t veh_h2 = memory.load32(Access::seat_veh_handle_2_r, adapter.esp_off(0x2cu));
        const std::uint32_t sp_max = memory.load32(Access::seat_p_max_check_r, seat_params + offsetof(SeatCameraParams, max_pitch_bits));
        const std::uint32_t sp_auto = memory.load32(Access::seat_p_auto_r, seat_params + offsetof(SeatCameraParams, auto_level_pitch_bits));
        const std::uint32_t slot2 = adapter.compute_obj_slot_2(veh_h2, sp_max, sp_auto);
        const std::uint32_t obj_data2 = memory.load32(Access::obj_data_2_r, obj_hdr + 0x44u);
        const std::uint32_t obj_datum2 = memory.load32(Access::obj_datum_2_r, obj_data2 + slot2 + 8u);
        bool has_pitch_bounds = adapter.check_xmm0_nonzero_against_xmm1();
        memory.store32(Access::local_auto_pitch_w, adapter.esp_off(0xcu), adapter.xmm2_bits());
        if (!has_pitch_bounds) {
            const std::uint32_t sp_min = memory.load32(Access::seat_p_min_check_r, seat_params + offsetof(SeatCameraParams, min_pitch_bits));
            has_pitch_bounds = adapter.is_nonzero_f32_against_xmm1(sp_min);
        }
        if (has_pitch_bounds) {
            const std::uint16_t sidx2 = memory.load16(Access::seat_index_2_r, adapter.esp_off(0x30u));
            const bool unseated2 = adapter.check_seat_unseated(sidx2);
            const std::uint32_t pmin_c = memory.load32(Access::seat_p_min_copy_r, seat_params + offsetof(SeatCameraParams, min_pitch_bits));
            memory.store32(Access::local_min_copy_w, adapter.esp_off(0x14u), adapter.set_xmm0_ret(pmin_c));
            const std::uint32_t pmax_c = memory.load32(Access::seat_p_max_copy_r, seat_params + offsetof(SeatCameraParams, max_pitch_bits));
            memory.store32(Access::local_max_copy_w, adapter.esp_off(0x10u), adapter.set_xmm0_ret(pmax_c));
            if (!unseated2) {
                const std::uint32_t vz = memory.load32(Access::veh_vel_z_check_r, obj_datum2 + 0x84u);
                const std::uint32_t min_spd = memory.load32(Access::min_speed_thresh_r, kMinSpeedThresholdAddr);
                if (adapter.is_gt_f32(vz, min_spd)) {
                    const std::uint32_t lyaw = memory.load32(Access::look_yaw_heading_r, look + offsetof(PlayerLookState, yaw_bits));
                    const std::uint32_t dir_x = adapter.fp_heading_begin_cos(lyaw, obj_datum2, memory.read64_bits(Access::level_elev_cos_r, kLevelingElevationRadAddr));
                    memory.store32(Access::local_dir_x_w, adapter.esp_off(0x1cu), dir_x);
                    const std::uint32_t dir_y = adapter.fp_heading_sin_y();
                    memory.store32(Access::local_dir_y_w, adapter.esp_off(0x20u), dir_y);
                    const std::uint32_t dir_z = adapter.fp_heading_sin_z(memory.read64_bits(Access::level_elev_sin_r, kLevelingElevationRadAddr));
                    memory.store32(Access::local_dir_z_w, adapter.esp_off(0x24u), dir_z);
                    adapter.call_dot_product();

                    const std::uint32_t one_b = memory.load32(Access::one_const_r, kOneFloatAddr);
                    adapter.compute_one_minus_dot(one_b);
                    const std::uint32_t mn = memory.load32(Access::local_min_adj_r, adapter.esp_off(0x14u));
                    memory.store32(Access::local_min_adj_w, adapter.esp_off(0x14u), adapter.sub_xmm0_into_xmm1(mn));
                    const std::uint32_t mx = memory.load32(Access::local_max_adj_r, adapter.esp_off(0x10u));
                    memory.store32(Access::local_max_adj_w, adapter.esp_off(0x10u), adapter.sub_xmm0_into_xmm1(mx));
                    const std::uint32_t au = memory.load32(Access::local_auto_adj_r, adapter.esp_off(0xcu));
                    memory.store32(Access::local_auto_adj_w, adapter.esp_off(0xcu), adapter.sub_xmm0_into_xmm1_and_copy(au));
                }
            }
            const std::uint32_t cmin = memory.load32(Access::clamp_pitch_min_r, kDefaultPitchMinAddr);
            const std::uint32_t lmin = memory.load32(Access::local_min_clamp_r, adapter.esp_off(0x14u));
            const std::uint32_t cmax = memory.load32(Access::clamp_pitch_max_r, kDefaultPitchMaxAddr);
            const int cl1 = adapter.clamp_f32_range(cmin, lmin, cmax);
            if (cl1 < 0) memory.store32(Access::local_min_clamp_lo_w, adapter.esp_off(0x14u), adapter.xmm0_bits());
            else if (cl1 > 0) memory.store32(Access::local_min_clamp_hi_w, adapter.esp_off(0x14u), adapter.xmm3_bits());

            const std::uint32_t lmax = memory.load32(Access::local_max_clamp_r, adapter.esp_off(0x10u));
            const int cl2 = adapter.clamp_f32_loaded(lmax);
            if (cl2 < 0) memory.store32(Access::local_max_clamp_lo_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
            else if (cl2 > 0) memory.store32(Access::local_max_clamp_hi_w, adapter.esp_off(0x10u), adapter.xmm3_bits());
        }

        // L18a6ac: auto-leveling pitch smoothing
        bool do_auto = adapter.is_xmm2_nonzero_against_xmm1();
        if (!do_auto) {
            const std::uint8_t af = memory.load8(Access::look_auto_flag_r, look + offsetof(PlayerLookState, auto_level_active));
            do_auto = adapter.is_nonzero_u8(af);
        }
        if (do_auto) {
            outcome = Outcome::seated_full_auto_level;
            const std::uint32_t lp = memory.load32(Access::look_pitch_1_r, look + offsetof(PlayerLookState, pitch_bits));
            const std::uint32_t tg = memory.load32(Access::time_globals_ptr_r, kGameTimeGlobalsPtrAddr);
            const std::uint32_t la = memory.load32(Access::local_auto_sub_r, adapter.esp_off(0xcu));
            const std::uint32_t lp2 = memory.load32(Access::look_pitch_diff_r, look + offsetof(PlayerLookState, pitch_bits));
            const std::uint32_t pscale = memory.load32(Access::pitch_accel_scale_r, kPitchAccelScaleAddr);
            const bool auto_is_zero = adapter.fp_pitch_delta_scale(lp, la, lp2, pscale);
            memory.store32(Access::local_auto_scale_w, adapter.esp_off(0xcu), adapter.fp_pop_single_spill());

            const std::uint32_t vz = memory.load32(Access::veh_vel_z_r, obj_datum2 + 0x90u);
            const std::uint32_t vy = memory.load32(Access::veh_vel_y_r, obj_datum2 + 0x8cu);
            const std::uint32_t vx = memory.load32(Access::veh_vel_x_r, obj_datum2 + 0x88u);
            const std::uint32_t dt = memory.load32(Access::time_dt_r, tg + 4u);
            memory.store32(Access::local_speed_dt_w, adapter.esp_off(0x18u), adapter.fp_speed_times_dt(vz, vy, vx, dt));

            if (!auto_is_zero) {
                const std::uint32_t sdt = memory.load32(Access::local_speed_dt_1_r, adapter.esp_off(0x18u));
                const std::uint32_t asc = memory.load32(Access::local_auto_scale_1_r, adapter.esp_off(0xcu));
                const std::uint32_t rate = memory.load32(Access::pitch_auto_rate_r, kPitchAutoReturnRateAddr);
                adapter.mul_three_to_xmm0(sdt, asc, rate);
            } else {
                const std::uint32_t cfg = memory.load32(Access::local_cfg_ptr_r, adapter.esp_off(0x28u));
                const std::uint32_t rate = memory.load32(Access::cfg_pitch_rate_r, cfg + 0x5cu);
                const std::uint32_t sdt = memory.load32(Access::local_speed_dt_2_r, adapter.esp_off(0x18u));
                const std::uint32_t asc = memory.load32(Access::local_auto_scale_2_r, adapter.esp_off(0xcu));
                adapter.mul_three_to_xmm0(rate, sdt, asc);
            }
            adapter.clamp_auto_step();
            const std::uint32_t lp3 = memory.load32(Access::look_pitch_add_r, look + offsetof(PlayerLookState, pitch_bits));
            memory.store32(Access::look_pitch_auto_w, look + offsetof(PlayerLookState, pitch_bits), adapter.add_to_xmm0(lp3));
        }
    }

    // L18a763: Smooth pitch_min / pitch_max bounds and apply delta_pitch
    const std::uint32_t tgt_min = memory.load32(Access::local_min_smooth_r, adapter.esp_off(0x14u));
    const std::uint32_t cur_min = memory.load32(Access::look_pmin_sub_r, look + offsetof(PlayerLookState, pitch_min_bits));
    const std::uint32_t sneg = memory.load32(Access::step_neg_r, kPitchClampStepNegAddr);
    const std::uint32_t spos = memory.load32(Access::step_pos_r, kPitchClampStepPosAddr);
    adapter.step_clamp_min(tgt_min, cur_min, sneg, spos);
    const std::uint32_t cur_min2 = memory.load32(Access::look_pmin_add_r, look + offsetof(PlayerLookState, pitch_min_bits));
    const std::uint32_t tgt_max = memory.load32(Access::local_max_smooth_r, adapter.esp_off(0x10u));
    const std::uint32_t new_min = adapter.add_min_and_load_tgt_max(cur_min2, tgt_max);
    memory.store32(Access::look_pmin_w, look + offsetof(PlayerLookState, pitch_min_bits), new_min);

    const std::uint32_t cur_max = memory.load32(Access::look_pmax_sub_r, look + offsetof(PlayerLookState, pitch_max_bits));
    adapter.step_clamp_max(cur_max);
    const std::uint32_t cur_max2 = memory.load32(Access::look_pmax_add_r, look + offsetof(PlayerLookState, pitch_max_bits));
    memory.store32(Access::look_pmax_w, look + offsetof(PlayerLookState, pitch_max_bits), adapter.add_to_xmm0(cur_max2));

    const std::uint32_t p_cur = memory.load32(Access::look_pitch_final_r, look + offsetof(PlayerLookState, pitch_bits));
    const std::uint32_t dpitch = memory.load32(Access::arg_delta_pitch_r, adapter.esp_off(0xbcu));
    const std::uint32_t pmin_f = memory.load32(Access::look_pmin_final_r, look + offsetof(PlayerLookState, pitch_min_bits));
    const bool below_min = adapter.apply_delta_pitch_and_cmp_min(p_cur, dpitch, pmin_f);
    memory.store32(Access::look_pitch_preclamp_w, look + offsetof(PlayerLookState, pitch_bits), adapter.xmm0_bits());
    if (below_min) {
        memory.store32(Access::look_pitch_clamp_lo_w, look + offsetof(PlayerLookState, pitch_bits), adapter.select_xmm1_to_xmm0());
        adapter.epilog_early();
    } else {
        const std::uint32_t pmax_f = memory.load32(Access::look_pmax_final_r, look + offsetof(PlayerLookState, pitch_max_bits));
        if (adapter.is_above_max(pmax_f)) {
            const std::uint32_t pmax_r = memory.load32(Access::look_pmax_reload_r, look + offsetof(PlayerLookState, pitch_max_bits));
            adapter.set_xmm0_bits(pmax_r);
        }
        memory.store32(Access::look_pitch_clamp_hi_w, look + offsetof(PlayerLookState, pitch_bits), adapter.xmm0_bits());
        adapter.epilog_late();
    }
    return outcome;
}

} // namespace vehicle_look_update_camera_angles
} // namespace halo2::native_vehicle_look_update_camera_angles
