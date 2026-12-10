#pragma once
// Native TU1.5 unit acceleration and exponential smoothing update (D05A0).
// Clears acceleration flags on the unit, queries seat/motion state (E65A0, D35C0),
// computes local-frame acceleration from finite-differenced position/velocity,
// raises threshold flags (including deferred-session gate 13B360), records updated
// position/velocity history, and applies exponential smoothing to unit+0x288..0x290.
#include <cstdint>

namespace halo2::native_unit_acceleration_update {

inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t game_time_global = 0x51df54u;
inline constexpr std::uint32_t session_global = 0x4f3218u;
inline constexpr std::uint32_t normal_prev_weight = 0x46a22cu;
inline constexpr std::uint32_t normal_curr_weight = 0x456918u;
inline constexpr std::uint32_t fast_prev_weight = 0x46a2bcu;
inline constexpr std::uint32_t fast_curr_weight = 0x46a12cu;
inline constexpr std::uint32_t handle_mask = 0xffffu;
inline constexpr std::uint32_t none = 0xffffffffu;

namespace unit_field {
inline constexpr std::uint32_t parent_handle = 0x14u;
inline constexpr std::uint32_t extra_state_byte = 0xaau;
inline constexpr std::uint32_t motion_flags_byte = 0x10au;
inline constexpr std::uint32_t accel_flags = 0x134u;
inline constexpr std::uint32_t seat_index = 0x1fcu;
inline constexpr std::uint32_t prev_pos_x = 0x270u;
inline constexpr std::uint32_t prev_pos_y = 0x274u;
inline constexpr std::uint32_t prev_pos_z = 0x278u;
inline constexpr std::uint32_t prev_vel_x = 0x27cu;
inline constexpr std::uint32_t prev_vel_y = 0x280u;
inline constexpr std::uint32_t prev_vel_z = 0x284u;
inline constexpr std::uint32_t smooth_x = 0x288u;
inline constexpr std::uint32_t smooth_y = 0x28cu;
inline constexpr std::uint32_t smooth_z = 0x290u;
inline constexpr std::uint32_t raw_x = 0x294u;
inline constexpr std::uint32_t raw_y = 0x298u;
inline constexpr std::uint32_t raw_z = 0x29cu;
} // namespace unit_field

namespace local {
inline constexpr std::uint32_t accel_x = 0x08u;
inline constexpr std::uint32_t accel_y = 0x0cu;
inline constexpr std::uint32_t accel_z = 0x10u;
inline constexpr std::uint32_t vel_x = 0x14u;
inline constexpr std::uint32_t vel_y = 0x18u;
inline constexpr std::uint32_t vel_z = 0x1cu;
inline constexpr std::uint32_t left_y = 0x24u;
inline constexpr std::uint32_t scale_x = 0x2cu;
inline constexpr std::uint32_t scale_y = 0x30u;
inline constexpr std::uint32_t scale_z = 0x34u;
inline constexpr std::uint32_t thresh_1 = 0x38u;
inline constexpr std::uint32_t thresh_2 = 0x3cu;
inline constexpr std::uint32_t mat_fwd_x = 0x44u;
inline constexpr std::uint32_t mat_fwd_y = 0x48u;
inline constexpr std::uint32_t mat_fwd_z = 0x4cu;
inline constexpr std::uint32_t mat_up_x = 0x5cu;
inline constexpr std::uint32_t mat_up_y = 0x60u;
inline constexpr std::uint32_t mat_up_z = 0x64u;
inline constexpr std::uint32_t mat_pos_x = 0x68u;
inline constexpr std::uint32_t mat_pos_y = 0x6cu;
inline constexpr std::uint32_t mat_pos_z = 0x70u;
} // namespace local

enum class Access {
    objects_table,
    objects_data_initial,
    unit_entry_initial,
    unit_flags_read,
    unit_flags_clear_26,
    unit_flags_clear_25,
    motion_flags_read,
    objects_data_recheck,
    unit_entry_recheck,
    extra_state_read,
    load_fwd_z,
    load_up_z,
    load_up_y,
    load_up_x,
    game_time_table,
    tick_rate_read,
    load_fwd_x_a,
    load_fwd_y_a,
    load_fwd_x_b,
    load_fwd_y_b,
    load_pos_z,
    load_prev_pos_z,
    load_pos_y,
    load_prev_pos_y,
    store_left_y,
    load_pos_x,
    load_prev_pos_x,
    store_vel_x,
    load_prev_vel_x,
    store_vel_y,
    load_prev_vel_y,
    store_vel_z,
    load_prev_vel_z,
    load_fwd_y_c,
    load_fwd_x_c,
    load_scale_x,
    store_local_ax,
    load_local_ax_abs,
    store_unit_raw_x,
    load_left_y_use,
    load_scale_y,
    store_local_ay,
    store_unit_raw_y,
    load_up_y_b,
    load_up_x_b,
    store_abs_ax,
    load_local_ay_abs,
    load_scale_z,
    store_local_az,
    store_abs_ay,
    load_local_az_abs,
    store_unit_raw_z,
    load_thresh_1,
    load_abs_ax_cmp,
    load_abs_ay_cmp,
    store_abs_az,
    load_abs_az_cmp,
    flag_set_25_read,
    flag_set_25_write,
    load_thresh_2,
    load_parent_handle,
    load_seat_index,
    session_table,
    session_mode,
    flag_set_26_read,
    flag_set_26_write,
    copy_pos_x,
    copy_pos_y,
    copy_pos_z,
    store_prev_pos_x,
    copy_vel_x,
    store_prev_pos_y,
    copy_vel_y,
    store_prev_pos_z,
    copy_vel_z,
    store_prev_vel_x,
    store_prev_vel_y,
    store_prev_vel_z,
    zero_raw_z,
    zero_raw_y,
    zero_raw_x,
    smooth_flags_read,
    load_normal_prev,
    load_normal_curr,
    fast_flags_read,
    load_fast_prev,
    load_fast_curr,
    fast_flags_write,
    load_smooth_x,
    load_raw_x_smooth,
    store_smooth_x,
    load_raw_y_smooth,
    load_smooth_y,
    store_smooth_y,
    load_smooth_z,
    load_raw_z_smooth,
    store_smooth_z,
    count,
};

struct Kept {
    std::uint32_t handle{};
    std::uint32_t unit{};
    std::uint32_t header_offset{};
    std::uint32_t objects_ptr{};
    std::uint32_t blocked{};
};

template<class Memory, class Frame>
void update_acceleration(Memory &memory, Frame &frame, std::uint32_t unit_handle) {
    using enum Access;
    Kept kept{};
    kept.handle = unit_handle;
    kept.objects_ptr = memory.load32(objects_table, objects_global);
    const auto data = memory.load32(objects_data_initial, kept.objects_ptr + 0x44u);
    kept.header_offset = frame.open_frame_and_offset(unit_handle);
    kept.unit = memory.load32(unit_entry_initial, data + kept.header_offset + 8u);

    const auto flags_in = memory.load32(unit_flags_read, kept.unit + unit_field::accel_flags);
    const auto cleared_26 = frame.clear_bit26(flags_in);
    const auto cleared_25 = frame.clear_bit25(cleared_26);
    memory.store32(unit_flags_clear_26, kept.unit + unit_field::accel_flags, cleared_26);
    memory.store32(unit_flags_clear_25, kept.unit + unit_field::accel_flags, cleared_25);

    const auto mflags = memory.load8(motion_flags_read, kept.unit + unit_field::motion_flags_byte);
    if (frame.has_motion_bit2(mflags)) {
        const auto data2 = memory.load32(objects_data_recheck, kept.objects_ptr + 0x44u);
        const auto obj2 = memory.load32(unit_entry_recheck, data2 + kept.header_offset + 8u);
        const auto extra = memory.load8(extra_state_read, obj2 + unit_field::extra_state_byte);
        if (frame.extra_is_nonzero(extra)) {
            frame.set_blocked_one(kept);
        } else if (frame.query_e65a0_allows(kept)) {
            frame.clear_blocked(kept);
        } else {
            frame.set_blocked_one(kept);
        }
    } else {
        frame.clear_blocked(kept);
    }

    if (frame.query_d35c0(kept) && frame.not_blocked(kept)) {
        frame.load_xmm1(memory.load32(load_fwd_z, frame.slot(local::mat_fwd_z)));
        frame.load_xmm2(memory.load32(load_up_z, frame.slot(local::mat_up_z)));
        frame.load_xmm4(memory.load32(load_up_y, frame.slot(local::mat_up_y)));
        frame.load_xmm5(memory.load32(load_up_x, frame.slot(local::mat_up_x)));
        const auto gt = memory.load32(game_time_table, game_time_global);
        const auto tick_rate = memory.load16(tick_rate_read, gt + 2u);

        const auto fwd_x_a = memory.load32(load_fwd_x_a, frame.slot(local::mat_fwd_x));
        const auto fwd_y_a = memory.load32(load_fwd_y_a, frame.slot(local::mat_fwd_y));
        frame.cross_step1(fwd_x_a, fwd_y_a);
        frame.cross_step2(memory.load32(load_fwd_x_b, frame.slot(local::mat_fwd_x)));
        frame.cross_step3(memory.load32(load_fwd_y_b, frame.slot(local::mat_fwd_y)));

        const auto pos_z = memory.load32(load_pos_z, frame.slot(local::mat_pos_z));
        const auto prev_pos_z = memory.load32(load_prev_pos_z, kept.unit + unit_field::prev_pos_z);
        frame.diff_pos_z(pos_z, prev_pos_z);
        frame.finish_left_z();
        const auto pos_y = memory.load32(load_pos_y, frame.slot(local::mat_pos_y));
        const auto prev_pos_y = memory.load32(load_prev_pos_y, kept.unit + unit_field::prev_pos_y);
        frame.diff_pos_y(pos_y, prev_pos_y);
        memory.store32(store_left_y, frame.slot(local::left_y), frame.xmm_bits(3u));
        const auto pos_x = memory.load32(load_pos_x, frame.slot(local::mat_pos_x));
        const auto prev_pos_x = memory.load32(load_prev_pos_x, kept.unit + unit_field::prev_pos_x);
        frame.diff_pos_x(pos_x, prev_pos_x);

        frame.scale_velocities(tick_rate);
        memory.store32(store_vel_x, frame.slot(local::vel_x), frame.xmm_bits(3u));
        frame.accel_x_from_vel(memory.load32(load_prev_vel_x, kept.unit + unit_field::prev_vel_x));
        memory.store32(store_vel_y, frame.slot(local::vel_y), frame.xmm_bits(4u));
        frame.accel_y_from_vel(memory.load32(load_prev_vel_y, kept.unit + unit_field::prev_vel_y));
        memory.store32(store_vel_z, frame.slot(local::vel_z), frame.xmm_bits(5u));
        frame.accel_z_from_vel(memory.load32(load_prev_vel_z, kept.unit + unit_field::prev_vel_z));

        frame.project_x_part1(memory.load32(load_fwd_y_c, frame.slot(local::mat_fwd_y)));
        const auto fwd_x_c = memory.load32(load_fwd_x_c, frame.slot(local::mat_fwd_x));
        const auto scale_x = memory.load32(load_scale_x, frame.slot(local::scale_x));
        frame.project_x_part2(fwd_x_c, scale_x);
        const auto ax_bits = frame.xmm_bits(1u);
        memory.store32(store_local_ax, frame.slot(local::accel_x), ax_bits);
        frame.push_x87(memory.load32(load_local_ax_abs, frame.slot(local::accel_x)));
        memory.store32(store_unit_raw_x, kept.unit + unit_field::raw_x, ax_bits);

        const auto left_y = memory.load32(load_left_y_use, frame.slot(local::left_y));
        const auto scale_y = memory.load32(load_scale_y, frame.slot(local::scale_y));
        frame.project_y_and_abs_x(left_y, scale_y);
        const auto ay_bits = frame.xmm_bits(0u);
        memory.store32(store_local_ay, frame.slot(local::accel_y), ay_bits);
        memory.store32(store_unit_raw_y, kept.unit + unit_field::raw_y, ay_bits);

        const auto up_y_b = memory.load32(load_up_y_b, frame.slot(local::mat_up_y));
        const auto up_x_b = memory.load32(load_up_x_b, frame.slot(local::mat_up_x));
        frame.project_z_part1(up_y_b, up_x_b);
        memory.store32(store_abs_ax, frame.slot(local::accel_x), frame.spill_pop_x87());
        frame.push_x87(memory.load32(load_local_ay_abs, frame.slot(local::accel_y)));
        frame.project_z_part2_and_abs_y(memory.load32(load_scale_z, frame.slot(local::scale_z)));
        const auto az_bits = frame.xmm_bits(2u);
        memory.store32(store_local_az, frame.slot(local::accel_z), az_bits);
        memory.store32(store_abs_ay, frame.slot(local::accel_y), frame.spill_pop_x87());
        frame.push_x87(memory.load32(load_local_az_abs, frame.slot(local::accel_z)));
        memory.store32(store_unit_raw_z, kept.unit + unit_field::raw_z, az_bits);

        frame.abs_z_and_cmp_thresh1(memory.load32(load_thresh_1, frame.slot(local::thresh_1)));
        frame.load_xmm2(memory.load32(load_abs_ax_cmp, frame.slot(local::accel_x)));
        frame.load_xmm3(memory.load32(load_abs_ay_cmp, frame.slot(local::accel_y)));
        memory.store32(store_abs_az, frame.slot(local::accel_z), frame.spill_pop_x87());
        frame.load_xmm4(memory.load32(load_abs_az_cmp, frame.slot(local::accel_z)));

        if (frame.thresh1_active() && frame.exceeds_thresh1()) {
            const auto old_flags = memory.load32(flag_set_25_read, kept.unit + unit_field::accel_flags);
            memory.store32(flag_set_25_write, kept.unit + unit_field::accel_flags, frame.or_bit25(old_flags));
        }

        if (frame.thresh2_active(memory.load32(load_thresh_2, frame.slot(local::thresh_2)))) {
            const auto parent = memory.load32(load_parent_handle, kept.unit + unit_field::parent_handle);
            if (frame.has_parent(parent)) {
                const auto seat = memory.load16(load_seat_index, kept.unit + unit_field::seat_index);
                if (frame.has_seat(seat)) {
                    const auto session = memory.load32(session_table, session_global);
                    const auto mode = memory.load32(session_mode, session + 8u);
                    bool allowed = true;
                    if (frame.session_is_two(mode)) {
                        allowed = frame.deferred_session_allows(kept);
                    }
                    if (allowed && frame.exceeds_thresh2()) {
                        const auto old_flags = memory.load32(flag_set_26_read, kept.unit + unit_field::accel_flags);
                        memory.store32(flag_set_26_write, kept.unit + unit_field::accel_flags, frame.or_bit26(old_flags));
                    }
                }
            }
        }

        const auto px = memory.load32(copy_pos_x, frame.slot(local::mat_pos_x));
        const auto py = memory.load32(copy_pos_y, frame.slot(local::mat_pos_y));
        const auto pz = memory.load32(copy_pos_z, frame.slot(local::mat_pos_z));
        memory.store32(store_prev_pos_x, kept.unit + unit_field::prev_pos_x, px);
        const auto vx = memory.load32(copy_vel_x, frame.slot(local::vel_x));
        memory.store32(store_prev_pos_y, kept.unit + unit_field::prev_pos_y, py);
        const auto vy = memory.load32(copy_vel_y, frame.slot(local::vel_y));
        memory.store32(store_prev_pos_z, kept.unit + unit_field::prev_pos_z, pz);
        const auto vz = memory.load32(copy_vel_z, frame.slot(local::vel_z));
        memory.store32(store_prev_vel_x, kept.unit + unit_field::prev_vel_x, vx);
        memory.store32(store_prev_vel_y, kept.unit + unit_field::prev_vel_y, vy);
        memory.store32(store_prev_vel_z, kept.unit + unit_field::prev_vel_z, vz);
    } else {
        const auto zero = frame.zero_xmm0();
        memory.store32(zero_raw_z, kept.unit + unit_field::raw_z, zero);
        memory.store32(zero_raw_y, kept.unit + unit_field::raw_y, zero);
        memory.store32(zero_raw_x, kept.unit + unit_field::raw_x, zero);
    }

    const auto sflags = memory.load32(smooth_flags_read, kept.unit + unit_field::accel_flags);
    frame.load_xmm0(memory.load32(load_normal_prev, normal_prev_weight));
    frame.load_xmm1(memory.load32(load_normal_curr, normal_curr_weight));
    if (frame.wants_fast_smooth(sflags)) {
        const auto f2 = memory.load32(fast_flags_read, kept.unit + unit_field::accel_flags);
        frame.load_xmm0(memory.load32(load_fast_prev, fast_prev_weight));
        frame.load_xmm1(memory.load32(load_fast_curr, fast_curr_weight));
        memory.store32(fast_flags_write, kept.unit + unit_field::accel_flags, frame.clear_bit28(f2));
    }

    const auto prev_sx = memory.load32(load_smooth_x, kept.unit + unit_field::smooth_x);
    const auto raw_sx = memory.load32(load_raw_x_smooth, kept.unit + unit_field::raw_x);
    const auto sx = frame.smooth_xz(prev_sx, raw_sx);
    memory.store32(store_smooth_x, kept.unit + unit_field::smooth_x, sx);

    const auto raw_sy = memory.load32(load_raw_y_smooth, kept.unit + unit_field::raw_y);
    const auto prev_sy = memory.load32(load_smooth_y, kept.unit + unit_field::smooth_y);
    const auto sy = frame.smooth_y(raw_sy, prev_sy);
    memory.store32(store_smooth_y, kept.unit + unit_field::smooth_y, sy);

    const auto prev_sz = memory.load32(load_smooth_z, kept.unit + unit_field::smooth_z);
    const auto raw_sz = memory.load32(load_raw_z_smooth, kept.unit + unit_field::raw_z);
    const auto sz = frame.smooth_z(prev_sz, raw_sz);
    memory.store32(store_smooth_z, kept.unit + unit_field::smooth_z, sz);

    frame.finish();
}

} // namespace halo2::native_unit_acceleration_update
