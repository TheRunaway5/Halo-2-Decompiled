#pragma once
// Native game logic for TU1.5 unit animation & activity update (DF880).
// Resolves the unit object and tag definition, validates its animation state,
// handles seated/parent vehicle or biped overrides, normalizes look/aiming
// vectors, updates saturated fire timers, runs animation/weapon/activity
// sub-updates (E2720, DEAE0, 1EDDA0, E4A40, activity state 1/3 handlers,
// E71A0, E06E0), handles vehicle/crouch power state, and finalizes with
// E8D80 and 113D30.
#include <cstdint>

namespace halo2::native_unit_activity_update {

namespace globals {
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances = 0x4f0414u;
inline constexpr std::uint32_t game_state_flags = 0x4f3218u;
inline constexpr std::uint32_t game_time_globals = 0x51df54u;
inline constexpr std::uint32_t float_zero = 0x46a0e8u;
inline constexpr std::uint32_t seat_eject_scale = 0x46a234u;
inline constexpr std::uint32_t aim_norm_sq_min = 0x46a560u;
inline constexpr std::uint32_t default_aim_vec = 0x474d04u;
inline constexpr std::uint32_t default_facing_vec = 0x474d08u;
} // namespace globals

inline constexpr std::uint32_t none_handle = 0xffffffffu;
inline constexpr std::uint32_t object_type_biped = 0u;
inline constexpr std::uint32_t object_type_vehicle = 1u;
inline constexpr std::uint32_t seat_stride = 0xb0u;
inline constexpr std::uint32_t default_control_a = 0x7000101u;
inline constexpr std::uint32_t default_control_b = 0x400000cu;

// Local frame offsets relative to active ESP (after sub 0x16c + 4 callee saves).
namespace local_offset {
inline constexpr std::uint32_t dirty_flag = 0x13u;
inline constexpr std::uint32_t tag_def_or_thresh = 0x14u;
inline constexpr std::uint32_t control_block = 0x18u;
inline constexpr std::uint32_t control_flags = 0x1cu;
inline constexpr std::uint32_t slot_byte_offset = 0x24u;
inline constexpr std::uint32_t seat_float_tmp = 0x28u;
inline constexpr std::uint32_t activity_state = 0x2cu;
inline constexpr std::uint32_t unit_handle_arg = 0x180u;
} // namespace local_offset

namespace unit_offset {
inline constexpr std::uint32_t tag_datum = 0x00u;
inline constexpr std::uint32_t parent_handle = 0x14u;
inline constexpr std::uint32_t anim_state_handle = 0xb4u;
inline constexpr std::uint32_t last_active_tick = 0xbcu;
inline constexpr std::uint32_t unit_flags_c1 = 0xc1u;
inline constexpr std::uint32_t child_handle_d4 = 0xd4u;
inline constexpr std::uint32_t state_flags_10a = 0x10au;
inline constexpr std::uint32_t motor_offset_12a = 0x12au;
inline constexpr std::uint32_t facing_vec = 0x150u;
inline constexpr std::uint32_t aim_vec = 0x1b0u;
inline constexpr std::uint32_t seat_index = 0x1fcu;
inline constexpr std::uint32_t control_bits = 0x348u;
inline constexpr std::uint32_t motor_flag_34a = 0x34au;
inline constexpr std::uint32_t vehicle_flip_timer = 0x34bu;
inline constexpr std::uint32_t crouch_state_34c = 0x34cu;
inline constexpr std::uint32_t timer_primary = 0x399u;
inline constexpr std::uint32_t timer_secondary = 0x39au;
inline constexpr std::uint32_t activity_mode = 0x3dcu;
} // namespace unit_offset

enum class Access : unsigned {
    object_headers_0,
    object_data_0,
    tag_instances_0,
    arg_unit_handle,
    unit_ptr_load,
    slot_offset_store,
    unit_tag_datum,
    tag_def_load,
    unit_parent_load,
    tag_def_store,
    unit_motor_offset,
    unit_anim_handle,
    control_0_zero,
    control_1_zero,
    control_2_zero,
    control_a_init,
    control_b_init,
    dirty_init,
    object_headers_1,
    object_data_1,
    parent_type_load,
    unit_activity_check_6,
    object_headers_after_e7e80,
    object_data_veh,
    parent_veh_ptr,
    game_state_0,
    game_state_mode_0,
    game_state_1,
    game_state_mode_1,
    veh_flip_timer_check,
    game_time_0,
    tick_rate_load,
    seat_eject_scale_load,
    seat_float_store,
    seat_float_reload,
    seat_thresh_spill,
    unit_seat_index,
    seat_thresh_load,
    unit_parent_reload,
    object_headers_seat,
    object_data_seat,
    seat_parent_ptr,
    seat_parent_tag,
    tag_instances_seat,
    seat_tag_def,
    seat_block_ptr,
    seat_eject_time_cmp,
    float_zero_seat,
    seat_eject_time_arg,
    veh_flip_timer_cmp,
    dirty_veh_store,
    object_data_biped,
    parent_biped_ptr,
    parent_biped_flags,
    dirty_biped_store,
    control_biped_store,
    unit_flags_free,
    unit_activity_check_2,
    tag_def_reload,
    tag_def_flags_264,
    facing_z_zero,
    float_zero_facing,
    default_facing_ptr,
    default_facing_x,
    facing_x_store,
    default_facing_y,
    facing_y_store,
    default_facing_z,
    facing_z_store,
    motor_param_7c,
    motor_flag_store,
    aim_x_load,
    aim_y_load,
    aim_z_load,
    aim_norm_min_load,
    default_aim_ptr,
    default_aim_x,
    aim_x_store,
    default_aim_y,
    aim_y_store,
    default_aim_z,
    aim_z_store,
    control_bits_0,
    timer_primary_load,
    timer_primary_inc_store,
    dirty_timer0_store,
    timer_primary_zero_store,
    control_bits_1,
    timer_secondary_load,
    timer_secondary_inc_store,
    dirty_timer1_store,
    timer_secondary_zero_store,
    local_84_init,
    local_86_init,
    dirty_load_e2720,
    activity_mode_read,
    dirty_store_e4a40,
    dirty_store_mode3,
    crouch_state_check,
    control_bits_mode1,
    dirty_store_mode1,
    unit_flags_power,
    unit_flags_c1_check,
    dirty_power_active,
    control_bits_clear_read,
    control_bits_clear_store,
    game_time_1,
    current_tick_load,
    last_active_tick_store,
    object_headers_final,
    object_data_final,
    slot_offset_reload,
    unit_ptr_reload,
    child_handle_d4_load,
    dirty_power_inactive,
    dirty_load_final,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.open_frame();

    const std::uint32_t obj_headers0 = memory.load32(object_headers_0, globals::object_headers);
    const std::uint32_t obj_data0 = memory.load32(object_data_0, obj_headers0 + 0x44u);
    const std::uint32_t tag_inst0 = memory.load32(tag_instances_0, globals::tag_instances);
    frame.save_callees();

    const std::uint32_t handle = memory.load32(arg_unit_handle, frame.local(local_offset::unit_handle_arg));
    const std::uint32_t slot_off = frame.object_slot_offset_eax(handle);
    const std::uint32_t unit = memory.load32(unit_ptr_load, obj_data0 + slot_off + 0x08u);
    memory.store32(slot_offset_store, frame.local(local_offset::slot_byte_offset), slot_off);

    const std::uint32_t tag_datum = memory.load32(unit_tag_datum, unit + unit_offset::tag_datum);
    const std::uint32_t tag_off = frame.tag_slot_offset_eax(tag_datum);
    const std::uint32_t tag_def = memory.load32(tag_def_load, tag_inst0 + tag_off + 0x08u);
    (void)memory.load32(unit_parent_load, unit + unit_offset::parent_handle);
    memory.store32(tag_def_store, frame.local(local_offset::tag_def_or_thresh), tag_def);

    frame.call_bcf70();
    const std::uint32_t motor_off = memory.load16(unit_motor_offset, unit + unit_offset::motor_offset_12a);
    const std::uint32_t anim_handle = memory.load32(unit_anim_handle, unit + unit_offset::anim_state_handle);
    frame.setup_post_bcf70(motor_off);

    if (frame.check_anim_missing(anim_handle)) {
        frame.finish();
        return;
    }

    // Initialize local control packet and invoke unit motor/activity prep (E52D0).
    const std::uint32_t zero = frame.zero_eax();
    memory.store32(control_0_zero, frame.local(0x18u), zero);
    memory.store32(control_1_zero, frame.local(0x1cu), zero);
    frame.push_edi(0xdf8f6u);
    memory.store32(control_2_zero, frame.local(0x24u), zero);
    memory.store32(control_a_init, frame.local(0x1cu), default_control_a);
    memory.store32(control_b_init, frame.local(0x20u), default_control_b);
    frame.call_e52d0();

    const std::uint32_t parent_handle = frame.esi_reg();
    const bool has_parent = frame.begin_parent_check(parent_handle);
    memory.store8(dirty_init, frame.local(local_offset::dirty_flag), frame.eax_reg());

    if (has_parent) {
        std::uint32_t obj_hdr = memory.load32(object_headers_1, globals::object_headers);
        const std::uint32_t obj_dat = memory.load32(object_data_1, obj_hdr + 0x44u);
        const std::uint32_t parent_slot = frame.object_slot_offset_esi(parent_handle);
        const std::uint32_t parent_type = memory.load8(parent_type_load, obj_dat + parent_slot + 0x03u);

        const std::uint32_t act = memory.load8(unit_activity_check_6, frame.unit() + unit_offset::activity_mode);
        if (frame.check_eq8(act, 6u, true)) {
            frame.call_e7e80();
            obj_hdr = memory.load32(object_headers_after_e7e80, globals::object_headers);
        }

        if (frame.check_parent_is_vehicle(parent_type)) {
            const std::uint32_t veh_data = memory.load32(object_data_veh, obj_hdr + 0x44u);
            (void)memory.load32(parent_veh_ptr, veh_data + frame.esi_reg() + 0x08u);
            frame.call_e58d0();

            const std::uint32_t gs0 = memory.load32(game_state_0, globals::game_state_flags);
            const std::uint32_t mode0 = memory.load8(game_state_mode_0, gs0 + 0x0cu);
            if (frame.check_ne8_mode4_a(mode0))
                frame.call_e5c50();

            const std::uint32_t gs1 = memory.load32(game_state_1, globals::game_state_flags);
            const std::uint32_t mode1 = memory.load8(game_state_mode_1, gs1 + 0x0cu);
            if (frame.check_ne8_mode4_b(mode1)) {
                const std::uint32_t flip = memory.load8(veh_flip_timer_check, frame.esi_reg() + unit_offset::vehicle_flip_timer);
                if (frame.check_flip_positive(flip)) {
                    const std::uint32_t gt = memory.load32(game_time_0, globals::game_time_globals);
                    const std::uint32_t tick_rate = memory.load16(tick_rate_load, gt + 0x02u);
                    frame.convert_tick_rate(tick_rate);
                    const std::uint32_t scale_bits = memory.load32(seat_eject_scale_load, globals::seat_eject_scale);
                    const std::uint32_t scaled_bits = frame.mul_xmm0_scalar(scale_bits);
                    memory.store32(seat_float_store, frame.local(local_offset::seat_float_tmp), scaled_bits);
                    frame.x87_push(memory.load32(seat_float_reload, frame.local(local_offset::seat_float_tmp)));
                    frame.x87_spill_int(seat_thresh_spill, frame.local(local_offset::tag_def_or_thresh));

                    const std::uint32_t seat_idx = memory.load16(unit_seat_index, frame.unit() + unit_offset::seat_index);
                    const bool has_seat = frame.check_seat_valid(seat_idx);
                    (void)memory.load32(seat_thresh_load, frame.local(local_offset::tag_def_or_thresh));
                    if (has_seat) {
                        const std::uint32_t p_hdl = memory.load32(unit_parent_reload, frame.unit() + unit_offset::parent_handle);
                        const std::uint32_t oh = memory.load32(object_headers_seat, globals::object_headers);
                        const std::uint32_t od = memory.load32(object_data_seat, oh + 0x44u);
                        const std::uint32_t p_idx3 = frame.object_slot_index3_ecx(p_hdl);
                        const std::uint32_t p_obj = memory.load32(seat_parent_ptr, od + p_idx3 * 4u + 0x08u);
                        const std::uint32_t p_tag = memory.load32(seat_parent_tag, p_obj);
                        const std::uint32_t ti = memory.load32(tag_instances_seat, globals::tag_instances);
                        const std::uint32_t t_off = frame.tag_slot_offset_ecx(p_tag);
                        const std::uint32_t s_def = memory.load32(seat_tag_def, ti + t_off + 0x08u);
                        frame.sign_extend_seat_to_ecx(seat_idx);
                        const std::uint32_t seats_base = memory.load32(seat_block_ptr, s_def + 0x1ccu);
                        const std::uint32_t seat_off = frame.seat_byte_offset_ecx();
                        const std::uint32_t eject_bits = memory.load32(seat_eject_time_cmp, seats_base + seat_off + 0x20u);
                        const std::uint32_t seat_ptr = frame.add_ecx(seat_off, seats_base);
                        const std::uint32_t zero_bits = memory.load32(float_zero_seat, globals::float_zero);
                        if (frame.check_eject_time_positive(eject_bits, zero_bits)) {
                            const std::uint32_t arg = memory.load32(seat_eject_time_arg, seat_ptr + 0x20u);
                            frame.call_1494f0(arg);
                        }
                    }

                    const std::uint32_t live_flip = memory.load8(veh_flip_timer_cmp, frame.esi_reg() + unit_offset::vehicle_flip_timer);
                    if (frame.check_flip_exceeds_thresh(live_flip))
                        frame.call_e8e10();
                }
            }
            memory.store8(dirty_veh_store, frame.local(local_offset::dirty_flag), 1u);
        } else if (frame.check_parent_is_biped(parent_type)) {
            const std::uint32_t biped_data = memory.load32(object_data_biped, obj_hdr + 0x44u);
            const std::uint32_t biped_obj = memory.load32(parent_biped_ptr, biped_data + frame.esi_reg() + 0x08u);
            const std::uint32_t bflags = memory.load8(parent_biped_flags, biped_obj + unit_offset::state_flags_10a);
            frame.prepare_biped_flag(bflags);
            memory.store8(dirty_biped_store, frame.local(local_offset::dirty_flag), 1u);
            const std::uint32_t ctrl = frame.compute_biped_control();
            memory.store32(control_biped_store, frame.local(local_offset::control_flags), ctrl);
        }
    } else {
        // Free-standing (unseated) unit: normalize facing/aiming, update fire timers, run activity graph.
        const std::uint32_t uflags = memory.load8(unit_flags_free, frame.unit() + unit_offset::state_flags_10a);
        bool reset_facing = frame.test_bit2_edx(uflags);
        if (!reset_facing) {
            const std::uint32_t act = memory.load8(unit_activity_check_2, frame.unit() + unit_offset::activity_mode);
            if (!frame.check_activity_is_2(act)) {
                const std::uint32_t tdef = memory.load32(tag_def_reload, frame.local(local_offset::tag_def_or_thresh));
                const std::uint32_t tflags = memory.load32(tag_def_flags_264, tdef + 0x264u);
                if (!frame.test_bit3_ecx(tflags))
                    reset_facing = true;
            }
        }
        if (reset_facing) {
            const std::uint32_t facing_addr = frame.prepare_facing_zero();
            memory.store32(facing_z_zero, frame.unit() + unit_offset::facing_vec + 0x08u, 0u);
            frame.call_30bd0();
            const std::uint32_t zero_bits = memory.load32(float_zero_facing, globals::float_zero);
            if (frame.check_facing_degenerate(zero_bits)) {
                const std::uint32_t def_ptr = memory.load32(default_facing_ptr, globals::default_facing_vec);
                const std::uint32_t fx = memory.load32(default_facing_x, def_ptr + 0x00u);
                memory.store32(facing_x_store, facing_addr + 0x00u, fx);
                const std::uint32_t fy = memory.load32(default_facing_y, def_ptr + 0x04u);
                memory.store32(facing_y_store, facing_addr + 0x04u, fy);
                const std::uint32_t fz = memory.load32(default_facing_z, def_ptr + 0x08u);
                memory.store32(facing_z_store, facing_addr + 0x08u, fz);
            }
        }

        (void)memory.load32(motor_param_7c, frame.ebx_reg() + 0x7cu);
        frame.call_df820();
        memory.store8(motor_flag_store, frame.unit() + unit_offset::motor_flag_34a, frame.eax_reg());

        // Check aiming vector norm-squared against minimum threshold.
        const std::uint32_t ax = memory.load32(aim_x_load, frame.unit() + unit_offset::aim_vec + 0x00u);
        const std::uint32_t ay = memory.load32(aim_y_load, frame.unit() + unit_offset::aim_vec + 0x04u);
        const std::uint32_t az = memory.load32(aim_z_load, frame.unit() + unit_offset::aim_vec + 0x08u);
        frame.compute_aim_squares(ax, ay, az);
        const std::uint32_t min_norm = memory.load32(aim_norm_min_load, globals::aim_norm_sq_min);
        if (frame.check_aim_below_min(min_norm)) {
            const std::uint32_t def_ptr = memory.load32(default_aim_ptr, globals::default_aim_vec);
            const std::uint32_t dx = memory.load32(default_aim_x, def_ptr + 0x00u);
            memory.store32(aim_x_store, frame.unit() + unit_offset::aim_vec + 0x00u, dx);
            const std::uint32_t dy = memory.load32(default_aim_y, def_ptr + 0x04u);
            memory.store32(aim_y_store, frame.unit() + unit_offset::aim_vec + 0x04u, dy);
            const std::uint32_t dz = memory.load32(default_aim_z, def_ptr + 0x08u);
            memory.store32(aim_z_store, frame.unit() + unit_offset::aim_vec + 0x08u, dz);
        }

        // Primary trigger hold timer (saturated int8 at +0x399).
        const std::uint32_t cb0 = memory.load8(control_bits_0, frame.unit() + unit_offset::control_bits);
        if (frame.check_trigger0_held(cb0)) {
            const std::uint32_t t0 = memory.load8(timer_primary_load, frame.unit() + unit_offset::timer_primary);
            if (frame.check_timer0_below_max(t0)) {
                const std::uint32_t next = frame.inc_al(t0);
                memory.store8(timer_primary_inc_store, frame.unit() + unit_offset::timer_primary, next);
            }
            memory.store8(dirty_timer0_store, frame.local(local_offset::dirty_flag), 1u);
        } else {
            memory.store8(timer_primary_zero_store, frame.unit() + unit_offset::timer_primary, 0u);
        }

        // Secondary trigger hold timer (saturated int8 at +0x39A).
        const std::uint32_t cb1 = memory.load8(control_bits_1, frame.unit() + unit_offset::control_bits);
        if (frame.check_trigger1_held(cb1)) {
            const std::uint32_t t1 = memory.load8(timer_secondary_load, frame.unit() + unit_offset::timer_secondary);
            if (frame.check_timer1_below_max(t1)) {
                const std::uint32_t next = frame.inc_al(t1);
                memory.store8(timer_secondary_inc_store, frame.unit() + unit_offset::timer_secondary, next);
            }
            memory.store8(dirty_timer1_store, frame.local(local_offset::dirty_flag), 1u);
        } else {
            memory.store8(timer_secondary_zero_store, frame.unit() + unit_offset::timer_secondary, 0u);
        }

        // Weapon, impulse, animation, and movement updates.
        frame.stage_e2720_args();
        memory.store16(local_84_init, frame.local(0x84u), 0xffffu);
        memory.store16(local_86_init, frame.local(0x86u), 0xffffu);
        frame.call_e2720();

        const std::uint32_t dirty0 = memory.load8(dirty_load_e2720, frame.local(local_offset::dirty_flag));
        frame.or_bl_with_al(dirty0);
        frame.call_deae0();
        frame.call_1edda0();
        frame.call_e4a40();
        frame.or_bl_with_al_live();

        const std::uint32_t mode = memory.load8(activity_mode_read, frame.esi_reg());
        const auto act_kind = frame.dec_mode(mode);
        memory.store8(dirty_store_e4a40, frame.local(local_offset::dirty_flag), frame.ebx_reg());

        if (act_kind == 1u) {
            frame.call_e65a0();
            if (frame.check_al_nonzero_mode1()) {
                frame.call_e6620();
            } else {
                const std::uint32_t crouch = memory.load16(crouch_state_check, frame.unit() + unit_offset::crouch_state_34c);
                if (frame.check_crouch_valid(crouch)) {
                    frame.call_e69a0();
                } else {
                    const std::uint32_t cb = memory.load8(control_bits_mode1, frame.unit() + unit_offset::control_bits);
                    if (frame.check_mode1_bit1(cb))
                        frame.call_e6b30();
                }
            }
            memory.store8(dirty_store_mode1, frame.local(local_offset::dirty_flag), 1u);
        } else if (frame.check_mode3()) {
            frame.call_e3440();
            frame.or_bl_with_al_live();
            frame.call_e61e0();
            frame.or_bl_with_al_live();
            memory.store8(dirty_store_mode3, frame.local(local_offset::dirty_flag), frame.ebx_reg());
        }
        frame.call_e71a0();
    }

    // Shared tail: post-update hooks, power/activity checks, E8D80, and 113D30.
    frame.call_e06e0();
    const std::uint32_t pflags = memory.load8(unit_flags_power, frame.unit() + unit_offset::state_flags_10a);
    bool active_power = false;
    if (frame.test_bit2_ecx_power(pflags)) {
        const std::uint32_t c1 = memory.load8(unit_flags_c1_check, frame.unit() + unit_offset::unit_flags_c1);
        active_power = frame.test_bit0_c1(c1);
    }

    if (active_power) {
        frame.call_116520();
        if (frame.check_116520_nonzero()) {
            frame.call_bda50_active();
            memory.store8(dirty_power_active, frame.local(local_offset::dirty_flag), 1u);
        } else {
            const std::uint32_t old_cb = memory.load8(control_bits_clear_read, frame.unit() + unit_offset::control_bits);
            const std::uint32_t new_cb = frame.mask_cb_fc(old_cb);
            memory.store8(control_bits_clear_store, frame.unit() + unit_offset::control_bits, new_cb);
        }
    } else {
        const std::uint32_t gt1 = memory.load32(game_time_1, globals::game_time_globals);
        const std::uint32_t tick = memory.load32(current_tick_load, gt1 + 0x08u);
        memory.store32(last_active_tick_store, frame.unit() + unit_offset::last_active_tick, tick);
        frame.call_bda50_inactive();

        const std::uint32_t oh = memory.load32(object_headers_final, globals::object_headers);
        const std::uint32_t od = memory.load32(object_data_final, oh + 0x44u);
        const std::uint32_t soff = memory.load32(slot_offset_reload, frame.local(local_offset::slot_byte_offset));
        const std::uint32_t uptr = memory.load32(unit_ptr_reload, od + soff + 0x08u);
        const std::uint32_t child_d4 = memory.load32(child_handle_d4_load, uptr + unit_offset::child_handle_d4);
        const bool has_child = frame.check_child_d4_valid(child_d4);
        memory.store8(dirty_power_inactive, frame.local(local_offset::dirty_flag), 1u);
        if (has_child)
            frame.call_b7e50(child_d4);
    }

    frame.call_e8d80();
    frame.call_113d30();
    const std::uint32_t final_dirty = memory.load8(dirty_load_final, frame.local(local_offset::dirty_flag));
    frame.combine_result(final_dirty);
    frame.finish();
}

} // namespace halo2::native_unit_activity_update
