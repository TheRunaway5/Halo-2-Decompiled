#pragma once
// Native game logic for TU1.5 unit vehicle-airborne AI alert update (E58D0).
// For AI occupants of eligible vehicles, periodically raycasts downward along
// world up and along predicted motion (BBE00 / E04B0 / 16C620 / 30BD0), then
// fires an AI vocalization stimulus (203AA0: 0x54 airborne fall, 0x55 high
// angular motion via 24570, or 0x56 standard jump) when airborne.
#include <cstdint>

namespace halo2::native_unit_vehicle_airborne_alert {

namespace globals {
inline constexpr std::uint32_t x87_angle_threshold = 0x41c4ccu;
inline constexpr std::uint32_t veh_speed_threshold = 0x456914u;
inline constexpr std::uint32_t ray_normal_z_threshold = 0x456918u;
inline constexpr std::uint32_t float_half = 0x46a0ccu;
inline constexpr std::uint32_t min_vel_len = 0x46a0e8u;
inline constexpr std::uint32_t vel_scale = 0x46a11cu;
inline constexpr std::uint32_t ray_length = 0x46a128u;
inline constexpr std::uint32_t ray_start_offset = 0x46a240u;
inline constexpr std::uint32_t world_up_vec_ptr = 0x474d1cu;
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances = 0x4f0414u;
inline constexpr std::uint32_t game_time = 0x51df54u;
inline constexpr std::uint32_t gravity_z_ptr = 0x52be68u;
} // namespace globals

inline constexpr std::uint32_t frame_size = 0x84u;
inline constexpr std::uint32_t none_handle = 0xffffffffu;
inline constexpr std::uint32_t excluded_anim_action = 0xe0000c3u;
inline constexpr std::uint32_t ray_flags_normal = 0x84000du;
inline constexpr std::uint32_t ray_flags_alt = 0x800001u;
inline constexpr std::uint32_t stimulus_fall = 0x54u;
inline constexpr std::uint32_t stimulus_spin = 0x55u;
inline constexpr std::uint32_t stimulus_jump = 0x56u;

enum class Access : unsigned {
    object_headers_ptr,
    object_data_ptr,
    arg_unit_handle,
    unit_ptr,
    parent_handle,
    vehicle_ptr,
    vehicle_def_datum,
    tag_instances_ptr,
    vehicle_def_ptr,
    vehicle_def_flags,
    vehicle_ptr_save,
    unit_ai_actor_init,
    unit_anim_mgr_off,
    unit_anim_action,
    game_time_ptr,
    current_tick,
    ticks_per_sec,
    unit_seat_tick,
    vehicle_airborne_byte,
    unit_last_check_tick,
    float_half_load,
    unit_last_check_store,
    world_up_ptr,
    ray1_start_off,
    up_x_start,
    origin_x_1,
    up_y_start,
    ray1_start_x_store,
    origin_y_1,
    up_z_start,
    origin_z_1,
    up_x_len,
    ray1_start_z_store,
    ray1_len_load,
    ray1_dx_store,
    up_y_len,
    ray1_dy_store,
    up_z_len,
    ray1_start_y_store,
    ray1_dz_store,
    ray1_sentinel_store,
    vehicle_reload_after_ray1,
    vel_scale_load,
    veh_vel_x,
    gravity_ptr,
    gravity_z,
    vel_x_store,
    veh_vel_y,
    vel_y_store,
    veh_vel_z,
    vel_z_store,
    min_vel_len_load,
    ray2_start_off,
    dir_x_load,
    origin_x_2,
    origin_y_2,
    dir_y_load,
    ray2_start_x_store,
    dir_z_load,
    ray2_start_y_store,
    origin_z_2,
    ray2_start_z_store,
    ray2_len_load,
    ray2_dx_store,
    ray2_dy_store,
    ray2_dz_store,
    ray2_sentinel_store,
    ray2_hit_z,
    ray2_hit_x,
    ray2_hit_y,
    ray2_hit_z_store,
    ray2_hit_z_reload,
    ray_normal_z_thresh_load,
    ray2_hit_x_store,
    ray2_hit_y_store,
    vehicle_reload_after_ray2,
    unit_ai_actor_post,
    veh_speed_load,
    veh_speed_thresh_load,
    x87_angle_thresh_load,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.open_frame();
    const std::uint32_t headers = memory.load32(object_headers_ptr, globals::object_headers);
    const std::uint32_t odata = memory.load32(object_data_ptr, headers + 0x44u);
    frame.save_ebp();
    const std::uint32_t uhandle = memory.load32(arg_unit_handle, frame.local(0x8cu));
    const std::uint32_t uslot = frame.unit_slot_and_save_edi(uhandle);
    const std::uint32_t unit = memory.load32(unit_ptr, odata + uslot * 4u + 0x08u);

    const std::uint32_t phandle = memory.load32(parent_handle, unit + 0x14u);
    const std::uint32_t pslot = frame.parent_slot(phandle);
    const std::uint32_t vehicle = memory.load32(vehicle_ptr, odata + pslot * 4u + 0x08u);

    const std::uint32_t vdatum = memory.load32(vehicle_def_datum, vehicle + 0x00u);
    const std::uint32_t tags = memory.load32(tag_instances_ptr, globals::tag_instances);
    const std::uint32_t vtag_off = frame.tag_offset(vdatum);
    const std::uint32_t vdef = memory.load32(vehicle_def_ptr, vtag_off + tags + 0x08u);
    const std::uint32_t vflags = memory.load32(vehicle_def_flags, vdef + 0xbcu);
    const bool veh_eligible = frame.test_vehicle_flag(vflags);
    memory.store32(vehicle_ptr_save, frame.local(0x14u), vehicle);
    if (!veh_eligible) {
        frame.finish_early();
        return;
    }

    const std::uint32_t actor0 = memory.load32(unit_ai_actor_init, unit + 0x12cu);
    if (!frame.has_ai_actor_init(actor0)) {
        frame.finish_early();
        return;
    }

    const std::uint32_t anim_off = memory.load16(unit_anim_mgr_off, unit + 0x12au);
    const std::uint32_t anim_act = memory.load32(unit_anim_action, frame.anim_action_addr(anim_off));
    if (frame.is_excluded_anim(anim_act)) {
        frame.finish_early();
        return;
    }

    const std::uint32_t gt = memory.load32(game_time_ptr, globals::game_time);
    const std::uint32_t cur_tick = memory.load32(current_tick, gt + 0x08u);
    const std::uint32_t tps = memory.load16(ticks_per_sec, gt + 0x02u);
    frame.save_ebx();
    const std::uint32_t seat_tick = memory.load32(unit_seat_tick, unit + 0x244u);
    frame.save_esi();
    if (!frame.seat_elapsed_exceeds_4s(cur_tick, seat_tick, tps)) {
        frame.finish_full();
        return;
    }

    const std::uint32_t air_byte = memory.load8(vehicle_airborne_byte, vehicle + 0x34cu);
    if (!frame.airborne_exceeds_1s(air_byte)) {
        frame.finish_full();
        return;
    }

    const std::uint32_t last_tick = memory.load32(unit_last_check_tick, unit + 0x38cu);
    if (!frame.is_first_check(last_tick)) {
        const std::uint32_t half_bits = memory.load32(float_half_load, globals::float_half);
        if (!frame.cooldown_elapsed(half_bits)) {
            frame.finish_full();
            return;
        }
    }

    memory.store32(unit_last_check_store, unit + 0x38cu, cur_tick);
    frame.query_origin_1();

    const std::uint32_t up = memory.load32(world_up_ptr, globals::world_up_vec_ptr);
    frame.load_xmm(0, ray1_start_off, globals::ray_start_offset);
    frame.load_xmm(1, up_x_start, up + 0x00u);
    frame.load_xmm(2, origin_x_1, frame.local(0x10u));
    const std::uint32_t sx1 = frame.mul_and_sub(1, 0, 2);
    frame.load_xmm(1, up_y_start, up + 0x04u);
    frame.mul_xmm(1, 0);
    memory.store32(ray1_start_x_store, frame.local(0x10u), sx1);
    frame.load_xmm(2, origin_y_1, frame.local(0x14u));
    const std::uint32_t sy1 = frame.sub_xmm(2, 1);
    frame.load_xmm(1, up_z_start, up + 0x08u);
    frame.mul_xmm(1, 0);
    frame.load_xmm(0, origin_z_1, frame.local(0x18u));
    const std::uint32_t sz1 = frame.sub_xmm(0, 1);
    frame.load_xmm(1, up_x_len, up + 0x00u);
    memory.store32(ray1_start_z_store, frame.local(0x18u), sz1);
    frame.load_xmm(0, ray1_len_load, globals::ray_length);
    const std::uint32_t dx1 = frame.mul_xmm_ret(1, 0);
    memory.store32(ray1_dx_store, frame.local(0x20u), dx1);
    frame.load_xmm(1, up_y_len, up + 0x04u);
    const std::uint32_t dy1 = frame.mul_xmm_ret(1, 0);
    memory.store32(ray1_dy_store, frame.local(0x24u), dy1);
    frame.load_xmm(1, up_z_len, up + 0x08u);
    const std::uint32_t dz1 = frame.mul_xmm_ret(1, 0);
    frame.set_eax_handle();
    memory.store32(ray1_start_y_store, frame.local(0x14u), sy1);
    memory.store32(ray1_dz_store, frame.local(0x28u), dz1);
    memory.store16(ray1_sentinel_store, frame.local(0x5cu), 0xffffu);

    const bool ray1_hit = frame.cast_ray_1();
    std::uint32_t veh_cur = memory.load32(vehicle_reload_after_ray1, frame.local(0x1cu));
    if (!frame.ray1_did_hit(ray1_hit)) {
        frame.load_xmm(0, vel_scale_load, globals::vel_scale);
        frame.load_xmm(1, veh_vel_x, veh_cur + 0x88u);
        const std::uint32_t grav = memory.load32(gravity_ptr, globals::gravity_z_ptr);
        frame.load_xmm(2, gravity_z, grav + 0x00u);
        const std::uint32_t vx = frame.mul_xmm_ret(1, 0);
        memory.store32(vel_x_store, frame.local(0x2cu), vx);
        frame.load_xmm(1, veh_vel_y, veh_cur + 0x8cu);
        const std::uint32_t vy = frame.mul_xmm_ret(1, 0);
        memory.store32(vel_y_store, frame.local(0x30u), vy);
        frame.load_xmm(1, veh_vel_z, veh_cur + 0x90u);
        const std::uint32_t vz = frame.compute_vel_z();
        frame.set_fall_flag_and_norm_arg();
        memory.store32(vel_z_store, frame.local(0x34u), vz);

        frame.normalize_velocity();
        const std::uint32_t min_len = memory.load32(min_vel_len_load, globals::min_vel_len);
        if (frame.vel_len_exceeds(min_len)) {
            frame.query_origin_2();
            frame.load_xmm(3, ray2_start_off, globals::ray_start_offset);
            frame.load_xmm(0, dir_x_load, frame.local(0x2cu));
            frame.load_xmm(2, origin_x_2, frame.local(0x10u));
            frame.load_xmm(4, origin_y_2, frame.local(0x14u));
            const std::uint32_t sx2 = frame.ray2_step_x();
            frame.load_xmm(1, dir_y_load, frame.local(0x30u));
            memory.store32(ray2_start_x_store, frame.local(0x10u), sx2);
            const std::uint32_t sy2 = frame.ray2_step_y();
            frame.load_xmm(2, dir_z_load, frame.local(0x34u));
            memory.store32(ray2_start_y_store, frame.local(0x14u), sy2);
            frame.ray2_mul_z();
            frame.load_xmm(3, origin_z_2, frame.local(0x18u));
            const std::uint32_t sz2 = frame.sub_xmm(3, 4);
            memory.store32(ray2_start_z_store, frame.local(0x18u), sz2);
            frame.load_xmm(3, ray2_len_load, globals::ray_length);
            const auto [dx2, dy2, dz2] = frame.ray2_scale_deltas();
            frame.set_eax_handle();
            memory.store32(ray2_dx_store, frame.local(0x20u), dx2);
            memory.store32(ray2_dy_store, frame.local(0x24u), dy2);
            memory.store32(ray2_dz_store, frame.local(0x28u), dz2);
            memory.store16(ray2_sentinel_store, frame.local(0x5cu), 0xffffu);

            if (frame.cast_ray_2()) {
                const std::uint32_t hz = memory.load32(ray2_hit_z, frame.local(0x68u));
                const std::uint32_t hx = memory.load32(ray2_hit_x, frame.local(0x60u));
                const std::uint32_t hy = memory.load32(ray2_hit_y, frame.local(0x64u));
                memory.store32(ray2_hit_z_store, frame.local(0x28u), hz);
                frame.load_xmm(0, ray2_hit_z_reload, frame.local(0x28u));
                const std::uint32_t nz_thresh = memory.load32(ray_normal_z_thresh_load, globals::ray_normal_z_threshold);
                const bool flat_ground = frame.compare_ray2_normal(nz_thresh);
                memory.store32(ray2_hit_x_store, frame.local(0x20u), hx);
                memory.store32(ray2_hit_y_store, frame.local(0x24u), hy);
                if (flat_ground) frame.clear_fall_flag();
            }
            veh_cur = memory.load32(vehicle_reload_after_ray2, frame.local(0x1cu));
        }
    }

    const std::uint32_t actor1 = memory.load32(unit_ai_actor_post, unit + 0x12cu);
    if (!frame.has_ai_actor_post(actor1)) {
        frame.finish_full();
        return;
    }

    if (frame.is_fall_flag_set()) {
        frame.select_stimulus_fall();
    } else {
        frame.load_xmm(0, veh_speed_load, veh_cur + 0x84u);
        const std::uint32_t sthresh = memory.load32(veh_speed_thresh_load, globals::veh_speed_threshold);
        if (frame.veh_speed_exceeds(sthresh)) {
            frame.call_24570(veh_cur + 0x94u);
            const std::uint32_t athresh = memory.load32(x87_angle_thresh_load, globals::x87_angle_threshold);
            frame.compare_x87_and_select_stimulus(athresh);
        } else {
            frame.select_stimulus_jump();
        }
    }

    frame.emit_stimulus();
    frame.finish_full();
}

} // namespace halo2::native_unit_vehicle_airborne_alert
