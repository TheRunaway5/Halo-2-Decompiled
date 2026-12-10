#pragma once
// Native TU1.5 player targeting input & aim-assist lead update (1AD4F0).
// Clears the caller's TargetingLeadLayout and TargetingResultLayout, checks
// camera mode (158290), resolves player/unit/weapon targeting parameters
// (CDBB0, 1ADC90, BCF70), reconstructs the aim ray from controller pitch/yaw
// (x87 FCOS/FSIN, optional CDCF0 override), queries aim assist (1ADF60),
// computes relative target angular lead from biped velocities (1AF490 x2), and
// publishes the acquired target datum/part and controlling player.
#include <cstddef>
#include <cstdint>

namespace halo2::native_targeting_input_update {

inline constexpr std::uint32_t players_globals_ptr_global = 0x4f54f0u;
inline constexpr std::uint32_t players_datum_array_global = 0x4f54f4u;
inline constexpr std::uint32_t player_control_globals_global = 0x4f9b54u;
inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t camera_valid_flag_global = 0x474c24u;
inline constexpr std::uint32_t camera_array_base = 0x4f655cu;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t horiz_len_sq_eps_global = 0x46a0ecu;

inline constexpr std::uint32_t player_record_stride = 0x21cu;
inline constexpr std::uint32_t control_slot_stride = 0x94u;
inline constexpr std::uint32_t camera_slot_stride = 0x358u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t stack_frame_bytes = 0xb8u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

inline constexpr std::uint32_t camera_mode_target = 0x158290u;
inline constexpr std::uint32_t unit_weapon_target = 0xcdbb0u;
inline constexpr std::uint32_t aim_params_target = 0x1adc90u;
inline constexpr std::uint32_t root_object_target = 0xbcf70u;
inline constexpr std::uint32_t aim_ray_override_target = 0xcdcf0u;
inline constexpr std::uint32_t aim_assist_query_target = 0x1adf60u;

struct TargetingLeadLayout {
    std::uint32_t yaw_rate;
    std::uint32_t pitch_rate;
    std::uint32_t assist_scale;
};
static_assert(offsetof(TargetingLeadLayout, yaw_rate) == 0x00u);
static_assert(offsetof(TargetingLeadLayout, pitch_rate) == 0x04u);
static_assert(offsetof(TargetingLeadLayout, assist_scale) == 0x08u);

struct TargetingResultLayout {
    std::uint32_t target_object;
    std::uint32_t target_model_part;
    std::uint32_t target_player;
    std::uint8_t pad_0c[0x0c];
    std::uint16_t flags_18;
    std::uint16_t pad_1a;
    std::uint32_t magnetism_strength;
    std::uint32_t autoaim_strength;
};
static_assert(offsetof(TargetingResultLayout, target_object) == 0x00u);
static_assert(offsetof(TargetingResultLayout, target_model_part) == 0x04u);
static_assert(offsetof(TargetingResultLayout, target_player) == 0x08u);
static_assert(offsetof(TargetingResultLayout, flags_18) == 0x18u);
static_assert(offsetof(TargetingResultLayout, magnetism_strength) == 0x1cu);
static_assert(offsetof(TargetingResultLayout, autoaim_strength) == 0x20u);

struct DatumArrayLayout {
    std::uint8_t pad_00[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::uint8_t pad_00[0x03];
    std::uint8_t object_type;
    std::uint8_t pad_04[0x04];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_type) == 0x03u);
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);

struct targeting_input_update {
    enum class Access : unsigned {
        arg_lead_init_read,
        lead_init_00_write,
        lead_init_04_write,
        lead_init_08_write,
        result_mag_zero_write,
        result_auto_zero_write,
        result_obj_init_write,
        result_part_init_write,
        result_plr_init_write,
        result_flags18_zero_write,
        players_globals_a_read,
        local_player_datum_a_read,
        players_array_a_read,
        players_data_a_read,
        local_player_rec_write,
        player_unit_a_read,
        control_globals_a_read,
        control_slot_idx_read,
        camera_valid_flag_read,
        players_globals_b_read,
        local_player_datum_b_read,
        control_globals_b_read,
        aim_pitch_cos_read,
        players_array_b_read,
        players_data_b_read,
        aim_yaw_cos_read,
        aim_dir_x_write,
        aim_yaw_sin_read,
        aim_dir_y_write,
        aim_pitch_sin_read,
        aim_dir_z_write,
        player_unit_b_read,
        local_player_rec_reload,
        player_team_read,
        assist_mag_read,
        assist_flags_b4_read,
        result_mag_write,
        assist_auto_read,
        result_auto_write,
        unit_one_read,
        assist_scale_read,
        arg_lead_reload,
        lead_scale_write,
        player_unit_vel_read,
        target_obj_datum_read,
        tgt_vel_z_read,
        plr_vel_z_read,
        rel_dir_y_read,
        tgt_vel_x_read,
        tgt_vel_y_read,
        plr_vel_x_read,
        plr_vel_y_read,
        rel_vel_z_write,
        rel_dir_x_read,
        horiz_eps_read,
        rel_vel_x_write,
        rel_vel_y_write,
        horiz_sq_write,
        horiz_sq_fld,
        lead_yaw_write,
        rel_vel_z_fld,
        rel_dir_y_fld,
        rel_vel_y_fld,
        rel_dir_x_fld,
        rel_vel_x_fld,
        rel_dir_z_mul_read,
        rel_dir_z_sq_a_read,
        rel_dir_z_sq_b_read,
        horiz_sq_add_read,
        lead_pitch_write,
        lead_yaw_zero_write,
        lead_pitch_zero_write,
        result_mag_chk_read,
        result_auto_chk_read,
        assist_lock_flag_read,
        assist_part_read,
        result_obj_commit_write,
        result_part_commit_write,
        result_obj_check_read,
        objects_array_read,
        objects_data_read,
        target_type_read,
        target_obj_ptr_read,
        target_ctrl_player_read,
        result_plr_commit_write,
    };

    enum class Outcome : unsigned {
        unsupported_camera_mode,
        aim_params_unavailable,
        no_aim_target_acquired,
        lead_degenerate_zero,
        lead_computed_non_unit_target,
        lead_computed_unit_target,
        invalid_user_no_camera_adjust,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t user_idx = frame.prologue_and_call_camera_mode();
        const std::uint32_t result = frame.ebx_val();
        const std::uint32_t lead = memory.load32(arg_lead_init_read, frame.esp_off(0xc4u));
        frame.zero_xmm0_ecx_and_init_esi();
        memory.store32(lead_init_00_write, lead + offsetof(TargetingLeadLayout, yaw_rate), 0u);
        memory.store32(lead_init_04_write, lead + offsetof(TargetingLeadLayout, pitch_rate), 0u);
        memory.store32(lead_init_08_write, lead + offsetof(TargetingLeadLayout, assist_scale), 0u);

        const bool cam_ok_zero = frame.set_esi_neg1_and_test_cam_mode();
        memory.store32(result_mag_zero_write, result + offsetof(TargetingResultLayout, magnetism_strength), frame.xmm0_bits());
        memory.store32(result_auto_zero_write, result + offsetof(TargetingResultLayout, autoaim_strength), frame.xmm0_bits());
        memory.store32(result_obj_init_write, result + offsetof(TargetingResultLayout, target_object), invalid_datum);
        memory.store32(result_part_init_write, result + offsetof(TargetingResultLayout, target_model_part), invalid_datum);
        memory.store32(result_plr_init_write, result + offsetof(TargetingResultLayout, target_player), invalid_datum);
        memory.store16(result_flags18_zero_write, result + offsetof(TargetingResultLayout, flags_18), 0u);

        frame.branch_on_initial_camera_mode();
        if (!cam_ok_zero && !frame.is_cam_mode_one()) {
            frame.finish_early_no_ebp();
            return Outcome::unsupported_camera_mode;
        }

        const bool user_valid_a = frame.check_user_valid_a(user_idx);
        std::uint32_t player_datum_a = invalid_datum;
        if (user_valid_a) {
            const std::uint32_t pglob = memory.load32(players_globals_a_read, players_globals_ptr_global);
            player_datum_a = memory.load32(local_player_datum_a_read, pglob + 0x0cu + user_idx * 4u);
        }
        const std::uint32_t parr_a = memory.load32(players_array_a_read, players_datum_array_global);
        const std::uint32_t pdat_a = memory.load32(players_data_a_read, parr_a + offsetof(DatumArrayLayout, data));
        const std::uint32_t prec_a = frame.compute_player_rec(player_datum_a, pdat_a);
        memory.store32(local_player_rec_write, frame.esp_off(0x08u), prec_a);
        (void)memory.load32(player_unit_a_read, prec_a + 0x2cu);
        const std::uint32_t weapon_datum = frame.push_ebp_and_call_unit_weapon();

        std::uint32_t ctrl_slot = invalid_datum;
        if (frame.check_user_valid_b(user_idx)) {
            const std::uint32_t cglob = memory.load32(control_globals_a_read, player_control_globals_global);
            const std::uint32_t off = frame.mul_control_stride(user_idx);
            ctrl_slot = memory.load16(control_slot_idx_read, cglob + off + 0x42u);
            ctrl_slot = frame.sign_extend_ctrl_slot(ctrl_slot);
        }

        if (!frame.call_aim_params(ctrl_slot, weapon_datum)) {
            frame.finish_with_ebp();
            return Outcome::aim_params_unavailable;
        }

        std::uint32_t cam_ptr = 0u;
        if (frame.zero_esi_and_check_user_valid(user_idx)) {
            const std::uint32_t cflag = memory.load16(camera_valid_flag_read, camera_valid_flag_global);
            if (frame.is_camera_flag_valid(cflag)) {
                cam_ptr = frame.compute_camera_ptr(user_idx);
            }
        }

        const std::uint32_t root_obj = frame.call_root_object(weapon_datum);
        std::uint32_t player_datum_b = invalid_datum;
        if (frame.set_eax_neg1_and_check_user_valid(user_idx)) {
            const std::uint32_t pglob = memory.load32(players_globals_b_read, players_globals_ptr_global);
            player_datum_b = memory.load32(local_player_datum_b_read, pglob + 0x0cu + user_idx * 4u);
        }

        const std::uint32_t cglob_b = memory.load32(control_globals_b_read, player_control_globals_global);
        const std::uint32_t coff_b = frame.mul_control_stride_edi(user_idx);
        const std::uint32_t pitch_bits = memory.load32(aim_pitch_cos_read, cglob_b + coff_b + 0x28u);
        const std::uint32_t yaw_ptr = frame.x87_cos_pitch_and_yaw_ptr(pitch_bits, cglob_b, coff_b);
        const std::uint32_t parr_b = memory.load32(players_array_b_read, players_datum_array_global);
        const std::uint32_t pdat_b = memory.load32(players_data_b_read, parr_b + offsetof(DatumArrayLayout, data));
        frame.scale_player_datum_b(player_datum_b);
        memory.load32(aim_yaw_cos_read, yaw_ptr);
        const std::uint32_t prec_b = frame.add_player_rec_b(pdat_b);
        frame.x87_cos_yaw_mul();
        frame.x87_spill(aim_dir_x_write, frame.esp_off(0x1cu));
        memory.load32(aim_yaw_sin_read, yaw_ptr);
        frame.x87_sin_yaw_mul();
        frame.x87_spill(aim_dir_y_write, frame.esp_off(0x20u));
        frame.restore_pitch_for_sine();
        memory.load32(aim_pitch_sin_read, yaw_ptr + 4u);
        frame.x87_sin_pitch();
        frame.x87_spill(aim_dir_z_write, frame.esp_off(0x24u));

        const std::uint32_t unit_b = memory.load32(player_unit_b_read, prec_b + 0x2cu);
        const bool had_unit_override = frame.is_datum_valid(unit_b, player_unit_b_read);
        if (had_unit_override) {
            frame.call_aim_ray_override();
        }

        const std::uint32_t prec_saved = memory.load32(local_player_rec_reload, frame.esp_off(0x0cu));
        const std::uint32_t team_raw = memory.load8(player_team_read, prec_saved + 0xc0u);
        if (!frame.call_aim_assist_query(team_raw, root_obj, cam_ptr)) {
            frame.finish_with_ebp();
            return Outcome::no_aim_target_acquired;
        }

        const std::uint32_t mag_bits = memory.load32(assist_mag_read, frame.esp_off(0x8cu));
        const std::uint32_t b4_flags = memory.load8(assist_flags_b4_read, frame.esp_off(0xb4u));
        const bool b4_override = frame.test_b4_bit1(b4_flags);
        memory.store32(result_mag_write, result + offsetof(TargetingResultLayout, magnetism_strength), mag_bits);
        const std::uint32_t auto_bits = memory.load32(assist_auto_read, frame.esp_off(0x90u));
        memory.store32(result_auto_write, result + offsetof(TargetingResultLayout, autoaim_strength), auto_bits);
        (void)memory.load32(unit_one_read, unit_one_global);
        frame.branch_on_assist_scale();
        if (!b4_override) {
            (void)memory.load32(assist_scale_read, frame.esp_off(0x94u));
        }
        const std::uint32_t lead_ptr = memory.load32(arg_lead_reload, frame.esp_off(0xc8u));
        const std::uint32_t plr_vel_ptr = frame.lea_eax_esp_34();
        memory.store32(lead_scale_write, lead_ptr + offsetof(TargetingLeadLayout, assist_scale), frame.xmm0_bits());
        const std::uint32_t plr_unit = memory.load32(player_unit_vel_read, prec_saved + 0x2cu);
        frame.call_biped_vel_player(plr_vel_ptr, plr_unit);

        const std::uint32_t tgt_obj = memory.load32(target_obj_datum_read, frame.esp_off(0x40u));
        frame.call_biped_vel_target(tgt_obj);

        (void)memory.load32(tgt_vel_z_read, frame.esp_off(0x30u));
        const std::uint32_t pvz = memory.load32(plr_vel_z_read, frame.esp_off(0x3cu));
        frame.sub_vel_z(pvz);
        (void)memory.load32(rel_dir_y_read, frame.esp_off(0x70u));
        (void)memory.load32(tgt_vel_x_read, frame.esp_off(0x28u));
        (void)memory.load32(tgt_vel_y_read, frame.esp_off(0x2cu));
        const std::uint32_t pvx = memory.load32(plr_vel_x_read, frame.esp_off(0x34u));
        frame.sub_vel_x(pvx);
        const std::uint32_t pvy = memory.load32(plr_vel_y_read, frame.esp_off(0x38u));
        frame.sub_vel_y(pvy);
        memory.store32(rel_vel_z_write, frame.esp_off(0x18u), frame.xmm0_bits());

        (void)memory.load32(rel_dir_x_read, frame.esp_off(0x6cu));
        frame.compute_horiz_sq();
        const std::uint32_t eps_bits = memory.load32(horiz_eps_read, horiz_len_sq_eps_global);
        const bool horiz_ok = frame.compare_horiz_sq(eps_bits);
        memory.store32(rel_vel_x_write, frame.esp_off(0x10u), frame.xmm3_bits());
        memory.store32(rel_vel_y_write, frame.esp_off(0x14u), frame.xmm4_bits());
        memory.store32(horiz_sq_write, frame.esp_off(0x0cu), frame.xmm1_bits());

        frame.branch_on_horiz_sq();
        if (horiz_ok) {
            const std::uint32_t hsq = memory.load32(horiz_sq_fld, frame.esp_off(0x0cu));
            const std::uint32_t yaw_lead = frame.compute_yaw_lead_and_sqrt_hsq(hsq);
            memory.store32(lead_yaw_write, lead_ptr + offsetof(TargetingLeadLayout, yaw_rate), yaw_lead);
            frame.zero_xmm0_after_yaw();
            const std::uint32_t rvz = memory.load32(rel_vel_z_fld, frame.esp_off(0x18u));
            frame.x87_pitch_term_z(rvz);
            const std::uint32_t rdy = memory.load32(rel_dir_y_fld, frame.esp_off(0x70u));
            frame.x87_push_float(rdy);
            const std::uint32_t rvy = memory.load32(rel_vel_y_fld, frame.esp_off(0x14u));
            frame.x87_mul_float(rvy);
            const std::uint32_t rdx = memory.load32(rel_dir_x_fld, frame.esp_off(0x6cu));
            frame.x87_push_float(rdx);
            const std::uint32_t rvx = memory.load32(rel_vel_x_fld, frame.esp_off(0x10u));
            frame.x87_mul_add_div_h(rvx);
            const std::uint32_t rdz1 = memory.load32(rel_dir_z_mul_read, frame.esp_off(0x74u));
            frame.x87_mul_sub_pitch_num(rdz1);
            const std::uint32_t rdz2 = memory.load32(rel_dir_z_sq_a_read, frame.esp_off(0x74u));
            frame.x87_push_float(rdz2);
            const std::uint32_t rdz3 = memory.load32(rel_dir_z_sq_b_read, frame.esp_off(0x74u));
            frame.x87_mul_float(rdz3);
            const std::uint32_t hsq2 = memory.load32(horiz_sq_add_read, frame.esp_off(0x0cu));
            frame.x87_add_div_pitch(hsq2);
            frame.x87_spill(lead_pitch_write, lead_ptr + offsetof(TargetingLeadLayout, pitch_rate));
            frame.finish_pitch_lead();
        } else {
            frame.zero_xmm0_degen();
            memory.store32(lead_yaw_zero_write, lead_ptr + offsetof(TargetingLeadLayout, yaw_rate), frame.xmm0_bits());
            memory.store32(lead_pitch_zero_write, lead_ptr + offsetof(TargetingLeadLayout, pitch_rate), frame.xmm0_bits());
        }

        bool commit_target = false;
        (void)memory.load32(result_mag_chk_read, result + offsetof(TargetingResultLayout, magnetism_strength));
        if (frame.xmm1_above_xmm0(result_mag_chk_read)) {
            commit_target = true;
        } else {
            (void)memory.load32(result_auto_chk_read, result + offsetof(TargetingResultLayout, autoaim_strength));
            if (frame.xmm1_above_xmm0(result_auto_chk_read)) {
                commit_target = true;
            } else {
                const std::uint32_t lock_flag = memory.load8(assist_lock_flag_read, frame.esp_off(0x68u));
                commit_target = frame.test_nonzero_byte(lock_flag);
            }
        }
        if (commit_target) {
            const std::uint32_t part = memory.load32(assist_part_read, frame.esp_off(0x44u));
            memory.store32(result_obj_commit_write, result + offsetof(TargetingResultLayout, target_object), tgt_obj);
            memory.store32(result_part_commit_write, result + offsetof(TargetingResultLayout, target_model_part), part);
        }

        bool committed_unit_player = false;
        const std::uint32_t final_obj = memory.load32(result_obj_check_read, result + offsetof(TargetingResultLayout, target_object));
        if (frame.is_datum_valid(final_obj, result_obj_check_read)) {
            const std::uint32_t oarr = memory.load32(objects_array_read, objects_datum_array_global);
            const std::uint32_t oidx3 = frame.mask_and_triple(final_obj);
            const std::uint32_t odat = memory.load32(objects_data_read, oarr + offsetof(DatumArrayLayout, data));
            const std::uint32_t hdr = frame.compute_obj_hdr(odat, oidx3);
            const std::uint32_t otype = memory.load8(target_type_read, hdr + offsetof(ObjectHeaderEntryLayout, object_type));
            if (frame.is_unit_object_type(otype)) {
                const std::uint32_t optr = memory.load32(target_obj_ptr_read, hdr + offsetof(ObjectHeaderEntryLayout, object_ptr));
                const std::uint32_t cplr = memory.load32(target_ctrl_player_read, optr + 0x13cu);
                memory.store32(result_plr_commit_write, result + offsetof(TargetingResultLayout, target_player), cplr);
                committed_unit_player = true;
            }
        }

        frame.finish_with_ebp();
        if (!user_valid_a && !had_unit_override) return Outcome::invalid_user_no_camera_adjust;
        if (!horiz_ok) return Outcome::lead_degenerate_zero;
        return committed_unit_player ? Outcome::lead_computed_unit_target : Outcome::lead_computed_non_unit_target;
    }
};

} // namespace halo2::native_targeting_input_update
