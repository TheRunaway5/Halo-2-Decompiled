#pragma once
// Native TU1.5 vehicle director camera and FOV updater (245400).
// Pure logic: resolves the user's player unit datum and look angles, builds the
// unit facing forward vector via x87 sin/cos (optionally adjusting via 0xCDCF0),
// computes camera pose via 245060, copies clip planes from globals, queries and
// clamps FOV via 189F20 into [min_fov, max_fov], and flags FOV transitions.
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_director_update_camera_fov {

inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t player_mapping_global = 0x4f54f0u;
inline constexpr std::uint32_t player_control_globals_global = 0x4f9b54u;
inline constexpr std::uint32_t game_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t fov_scale_global = 0x47da8cu;
inline constexpr std::uint32_t min_fov_global = 0x56d324u;
inline constexpr std::uint32_t max_fov_global = 0x56d328u;
inline constexpr std::uint32_t fov_blend_time_global = 0x46a458u;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;
inline constexpr std::uint32_t ret_pop_bytes = 12u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t player_control_stride = 0x94u;
inline constexpr std::uint32_t adjust_forward_target = 0xcdcf0u;

struct PlayersTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayersTable, data_ptr) == 0x44u);

struct PlayerMapping {
    std::uint8_t reserved[0xc];
    std::uint32_t user_player_datums[4];
};
static_assert(offsetof(PlayerMapping, user_player_datums) == 0xcu);

struct PlayerRecord {
    std::uint8_t reserved[0x2c];
    std::uint32_t unit_datum;
};
static_assert(offsetof(PlayerRecord, unit_datum) == 0x2cu);

struct PlayerControlSlot {
    std::uint8_t reserved[0x24];
    std::uint32_t yaw;
    std::uint32_t pitch;
};
static_assert(offsetof(PlayerControlSlot, yaw) == 0x24u);
static_assert(offsetof(PlayerControlSlot, pitch) == 0x28u);

struct GameGlobals {
    std::uint8_t reserved[0xf4];
    std::uint32_t camera_defaults_ptr;
};
static_assert(offsetof(GameGlobals, camera_defaults_ptr) == 0xf4u);

struct CameraDefaults {
    std::uint8_t reserved[0x18];
    std::uint32_t clip_near;
    std::uint32_t clip_far;
};
static_assert(offsetof(CameraDefaults, clip_near) == 0x18u);
static_assert(offsetof(CameraDefaults, clip_far) == 0x1cu);

struct DirectorCameraOutput {
    std::uint8_t reserved0[0x1c];
    std::uint32_t clip_near;
    std::uint32_t clip_far;
    std::uint32_t reserved24;
    std::uint32_t fov;
    std::uint8_t reserved2c[0x64];
    std::uint8_t fov_changed;
    std::uint8_t reserved91[0x13];
    std::uint32_t fov_blend_time;
};
static_assert(offsetof(DirectorCameraOutput, clip_near) == 0x1cu);
static_assert(offsetof(DirectorCameraOutput, clip_far) == 0x20u);
static_assert(offsetof(DirectorCameraOutput, fov) == 0x28u);
static_assert(offsetof(DirectorCameraOutput, fov_changed) == 0x90u);
static_assert(offsetof(DirectorCameraOutput, fov_blend_time) == 0xa4u);

namespace vehicle_director_update_camera_fov {

enum class Access : unsigned {
    players_table_read,
    arg_director_read,
    user_index_read,
    player_mapping_read,
    user_player_check_read,
    user_player_datum_read,
    players_data_first_read,
    player_unit_first_read,
    user_player_second_read,
    player_control_globals_read,
    control_pitch_cos_read,
    players_data_second_read,
    control_yaw_cos_read,
    player_unit_second_read,
    local_fwd_x_write,
    control_yaw_sin_read,
    local_fwd_y_write,
    control_pitch_sin_read,
    local_fwd_z_write,
    arg_camera_out_read,
    game_globals_read,
    camera_defaults_ptr_read,
    clip_near_read,
    clip_far_read,
    local_clip_near_write,
    local_clip_near_read,
    camera_clip_near_write,
    local_clip_far_write,
    local_clip_far_read,
    camera_clip_far_write,
    user_index_fov_read,
    fov_scale_read,
    min_fov_read,
    camera_fov_unclamped_write,
    max_fov_read,
    arg_fov_cache_read,
    camera_fov_clamped_write,
    prev_fov_read,
    fov_blend_time_read,
    camera_fov_reread,
    camera_fov_blend_write,
    camera_fov_changed_write,
    fov_cache_write,
};

enum class Outcome : unsigned {
    invalid_user_fov_unchanged,
    invalid_player_fov_changed,
    clamped_min_fov,
    clamped_max_fov,
    in_range_with_adjust_changed,
    in_range_no_adjust_unchanged,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t players_tbl = memory.load32(players_table_read, players_table_global);
    frame.prologue_push_ebx();
    const std::uint32_t director = memory.load32(arg_director_read, frame.esp_off(0x18u));
    const std::uint32_t user_idx = memory.load32(user_index_read, director);
    const bool user_invalid = frame.check_user_invalid_and_push_esi(user_idx);
    const std::uint32_t mapping = memory.load32(player_mapping_read, player_mapping_global);
    frame.push_edi();

    bool resolved_player = false;
    if (!user_invalid) {
        const std::uint32_t p_chk = memory.load32(user_player_check_read,
            mapping + offsetof(PlayerMapping, user_player_datums) + user_idx * 4u);
        if (frame.is_valid_player_datum_check(p_chk)) {
            std::uint32_t p_datum = frame.init_eax_invalid_check_user(user_idx);
            if (!user_invalid) {
                p_datum = memory.load32(user_player_datum_read,
                    mapping + offsetof(PlayerMapping, user_player_datums) + user_idx * 4u);
            }
            const std::uint32_t p_data = memory.load32(players_data_first_read, players_tbl + offsetof(PlayersTable, data_ptr));
            const std::uint32_t p_off = frame.player_offset(p_datum);
            (void)memory.load32(player_unit_first_read, p_data + p_off + offsetof(PlayerRecord, unit_datum));
            resolved_player = true;
        } else {
            frame.set_edi_invalid();
        }
    } else {
        frame.set_edi_invalid();
    }

    std::uint32_t p_datum2 = frame.init_eax_invalid_and_check_user(user_idx);
    if (!user_invalid) {
        p_datum2 = memory.load32(user_player_second_read,
            mapping + offsetof(PlayerMapping, user_player_datums) + user_idx * 4u);
    }

    const std::uint32_t ctrl_globals = memory.load32(player_control_globals_read, player_control_globals_global);
    const std::uint32_t ctrl_off = frame.mul_control_stride(user_idx);
    const std::uint32_t pitch_bits0 = memory.load32(control_pitch_cos_read,
        ctrl_globals + ctrl_off + offsetof(PlayerControlSlot, pitch));
    const std::uint32_t yaw_ptr = frame.compute_cos_pitch_and_yaw_ptr(pitch_bits0, ctrl_globals, ctrl_off);

    const std::uint32_t p_data2 = memory.load32(players_data_second_read, players_tbl + offsetof(PlayersTable, data_ptr));
    const std::uint32_t p_off2 = frame.player_offset(p_datum2);
    const std::uint32_t yaw_bits0 = memory.load32(control_yaw_cos_read, yaw_ptr);
    const std::uint32_t p_rec = frame.add_pdata_and_cos_yaw(p_off2, p_data2, yaw_bits0);
    const std::uint32_t unit2 = memory.load32(player_unit_second_read, p_rec + offsetof(PlayerRecord, unit_datum));
    const bool unit2_valid = frame.check_unit2_valid(unit2);

    const std::uint32_t fwd_x = frame.mul_and_spill_fwd_x();
    memory.store32(local_fwd_x_write, frame.esp_off(0xcu), fwd_x);
    const std::uint32_t yaw_bits1 = memory.load32(control_yaw_sin_read, yaw_ptr);
    const std::uint32_t fwd_y = frame.sin_yaw_and_spill_fwd_y(yaw_bits1);
    memory.store32(local_fwd_y_write, frame.esp_off(0x10u), fwd_y);
    frame.pop_cos_pitch();
    const std::uint32_t pitch_bits1 = memory.load32(control_pitch_sin_read, yaw_ptr + 4u);
    const std::uint32_t fwd_z = frame.sin_pitch_and_spill_fwd_z(pitch_bits1);
    memory.store32(local_fwd_z_write, frame.esp_off(0x14u), fwd_z);

    if (unit2_valid) {
        frame.call_adjust_forward(adjust_forward_target);
    }

    const std::uint32_t cam_out = memory.load32(arg_camera_out_read, frame.esp_off(0x24u));
    frame.call_update_camera_pose(cam_out);

    const std::uint32_t gg = memory.load32(game_globals_read, game_globals_global);
    const std::uint32_t defs = memory.load32(camera_defaults_ptr_read, gg + offsetof(GameGlobals, camera_defaults_ptr));
    const std::uint32_t clip_near = memory.load32(clip_near_read, defs + offsetof(CameraDefaults, clip_near));
    const std::uint32_t clip_far = memory.load32(clip_far_read, defs + offsetof(CameraDefaults, clip_far));
    memory.store32(local_clip_near_write, frame.esp_off(0xcu), clip_near);
    const std::uint32_t near_f = memory.load32(local_clip_near_read, frame.esp_off(0xcu));
    memory.store32(camera_clip_near_write, cam_out + offsetof(DirectorCameraOutput, clip_near), frame.load_xmm0_and_bits(near_f));
    memory.store32(local_clip_far_write, frame.esp_off(0x10u), clip_far);
    const std::uint32_t far_f = memory.load32(local_clip_far_read, frame.esp_off(0x10u));
    memory.store32(camera_clip_far_write, cam_out + offsetof(DirectorCameraOutput, clip_far), frame.load_xmm0_and_bits(far_f));

    (void)memory.load32(user_index_fov_read, director);
    frame.call_query_fov();
    const std::uint32_t scale = memory.load32(fov_scale_read, fov_scale_global);
    const std::uint32_t min_f = memory.load32(min_fov_read, min_fov_global);
    const bool lt_min = frame.scale_fov_and_check_lt_min(scale, min_f);
    memory.store32(camera_fov_unclamped_write, cam_out + offsetof(DirectorCameraOutput, fov), frame.xmm0_bits());

    int clamp_state = 0; // -1 min, +1 max, 0 in range
    if (lt_min) {
        frame.assign_xmm0_from_xmm1();
        clamp_state = -1;
    } else {
        const std::uint32_t max_f = memory.load32(max_fov_read, max_fov_global);
        if (frame.check_gt_max(max_f)) {
            frame.assign_xmm0_from_xmm1();
            clamp_state = 1;
        }
    }

    const std::uint32_t fov_cache = memory.load32(arg_fov_cache_read, frame.esp_off(0x1cu));
    memory.store32(camera_fov_clamped_write, cam_out + offsetof(DirectorCameraOutput, fov), frame.xmm0_bits());
    const std::uint32_t prev_fov = memory.load32(prev_fov_read, fov_cache);
    const bool fov_diff = frame.check_fov_changed(prev_fov);
    if (fov_diff) {
        const std::uint32_t blend_t = memory.load32(fov_blend_time_read, fov_blend_time_global);
        const std::uint32_t cur_fov = memory.load32(camera_fov_reread, cam_out + offsetof(DirectorCameraOutput, fov));
        memory.store32(camera_fov_blend_write, cam_out + offsetof(DirectorCameraOutput, fov_blend_time), frame.load_xmm0_and_bits(blend_t));
        memory.store8(camera_fov_changed_write, cam_out + offsetof(DirectorCameraOutput, fov_changed), 1u);
        memory.store32(fov_cache_write, fov_cache, cur_fov);
    }

    frame.finish();
    if (user_invalid && !fov_diff) return Outcome::invalid_user_fov_unchanged;
    if (!resolved_player && fov_diff) return Outcome::invalid_player_fov_changed;
    if (clamp_state < 0) return Outcome::clamped_min_fov;
    if (clamp_state > 0) return Outcome::clamped_max_fov;
    return (unit2_valid && fov_diff) ? Outcome::in_range_with_adjust_changed : Outcome::in_range_no_adjust_unchanged;
}

} // namespace vehicle_director_update_camera_fov
} // namespace halo2::native_vehicle_director_update_camera_fov
