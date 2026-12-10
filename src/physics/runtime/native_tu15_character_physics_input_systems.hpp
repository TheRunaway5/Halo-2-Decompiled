#pragma once
// Native TU1.5 character physics step input setup & heading rotation clamp (1EDE60).
// Populates the character physics input workspace from descriptor/stack arguments,
// queries ground angular velocity (1D5970), applies Rodrigues rotation around the
// up axis (FSIN/FCOS), and snaps to the desired facing when rotation overshoots
// or diverges from the target direction.
#include <cstdint>

namespace halo2::native_character_physics_input {

inline constexpr std::uint32_t havok_components_global = 0x52be5cu;
inline constexpr std::uint32_t game_time_global = 0x51df54u;
inline constexpr std::uint32_t zero_vec_global = 0x474d04u;
inline constexpr std::uint32_t default_step_addr = 0x46aa80u;
inline constexpr std::uint32_t ang_epsilon_addr = 0x46a0ecu;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t half_constant = 0x46a0ccu;
inline constexpr std::uint32_t align_threshold_addr = 0x46a63cu;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;

enum class Access {
    havok_table,
    havok_data,
    desc_byte0,
    store_out_0,
    arg_28,
    store_out_18,
    store_out_8,
    desc_field_8,
    store_out_c,
    desc_field_c,
    arg_2c,
    store_out_10,
    store_out_24,
    arg_flag_30,
    store_out_14_zero,
    arg_vec_74_ptr,
    store_out_1c,
    store_out_20,
    store_out_14_b0,
    arg_flag_44,
    load_flags_b1,
    store_flags_b1,
    arg_flag_48,
    load_flags_b2,
    store_flags_b2,
    arg_flag_4c,
    load_flags_b3,
    store_flags_b3,
    arg_flag_50,
    load_flags_b4,
    store_flags_b4,
    havok_comp_flags,
    store_flags_b6,
    arg_f54,
    store_out_130,
    arg_f58,
    store_out_134,
    arg_vec_5c_ptr,
    vec_5c_x,
    store_dc_x,
    vec_5c_y,
    store_dc_y,
    vec_5c_z,
    store_dc_z,
    arg_vec_60_ptr,
    vec_60_x,
    store_e8_x,
    vec_60_y,
    store_e8_y,
    vec_60_z,
    store_e8_z,
    arg_vec_64_ptr,
    vec_64_x,
    store_f4_x,
    vec_64_y,
    store_f4_y,
    vec_64_z,
    store_f4_z,
    arg_vec_68_ptr,
    vec_68_x,
    store_100_x,
    vec_68_y,
    store_100_y,
    vec_68_z,
    store_100_z,
    arg_vec_70_ptr,
    vec_70_x,
    store_118_x,
    vec_70_y,
    store_118_y,
    vec_70_z,
    arg_vec_6c_ptr,
    store_118_z,
    vec_6c_x,
    load_default_step,
    store_10c_x,
    vec_6c_y,
    store_10c_y,
    vec_6c_z,
    store_10c_z,
    vec_74_x,
    store_124_x,
    vec_74_y,
    store_124_y,
    vec_74_z,
    arg_78,
    store_124_z,
    load_zero_vec_ptr,
    store_out_14c,
    zero_vec_x,
    store_138_x,
    zero_vec_y,
    store_138_y,
    zero_vec_z,
    store_out_144,
    store_138_z,
    store_out_148,
    store_out_4_zero,
    sub_field_68,
    sub_field_0,
    sub_field_6,
    arg_flag_40,
    arg_28_for_1d5,
    load_ang_speed_x87,
    load_out_20,
    load_vel_x,
    store_scaled_vx,
    load_vel_y,
    load_ang_eps_x87,
    store_scaled_vy,
    load_vel_z,
    store_scaled_vz,
    reload_ang_speed_x87,
    fwd_x_copy,
    store_rot_x_init,
    fwd_y_copy,
    store_rot_y_init,
    game_time_ptr,
    game_time_dt,
    fwd_z_copy,
    load_rot_y_1,
    axis_z_1,
    store_rot_z_init,
    load_rot_z_1,
    axis_y_1,
    axis_z_2,
    load_rot_x_1,
    arg_flag_3c,
    axis_x_1,
    load_one_rodrigues,
    axis_x_2,
    store_sin_val,
    store_cos_val,
    load_cos_1,
    axis_x_3,
    axis_y_2,
    axis_x_4,
    axis_z_3,
    axis_y_3,
    load_sin_1,
    axis_y_4,
    store_rot_x_out,
    load_cos_2,
    axis_z_4,
    store_rot_y_out,
    store_rot_z_out,
    arg_flag_38,
    arg_desired_ptr,
    fwd_y_dot,
    des_y_dot,
    fwd_z_dot,
    des_z_dot,
    des_x_dot,
    fwd_x_dot,
    load_half_dot,
    store_dot_fwd,
    fwd_z_c1,
    des_z_c1,
    fwd_y_c1,
    des_y_c1,
    fwd_x_c1,
    des_z_c2,
    des_x_c1,
    fwd_y_c2,
    des_z_c3,
    rot_x_c1,
    fwd_z_c2,
    des_x_c2,
    fwd_x_c2,
    des_y_c2,
    des_z_c4,
    des_y_c3,
    des_x_c3,
    des_x_c4,
    store_tmp_44,
    des_y_c4,
    rot_x_c2,
    store_cross_y,
    reload_tmp_44,
    reload_dot_fwd_1,
    load_align_thresh,
    store_cross_z,
    des_y_d2,
    des_x_d2,
    rot_x_d2,
    des_z_d2,
    reload_dot_fwd_2,
    axis_z_s1,
    axis_y_s1,
    axis_x_s1,
    axis_z_s2,
    load_cross_z,
    axis_y_s2,
    load_cross_y,
    axis_x_s2,
    des_x_snap,
    des_y_snap,
    des_z_snap,
    load_flags_snap,
    store_snap_x,
    store_flags_snap,
    store_snap_y,
    store_snap_z,
    rot_x_keep,
    rot_y_keep,
    rot_z_keep,
    store_keep_x,
    store_keep_y,
    store_keep_z,
    count,
};

struct Kept {
    std::uint32_t unit_sub{};
    std::uint32_t axis_ptr{};
    std::uint32_t out_state{};
};

template<class Memory, class Frame>
void setup_character_input(Memory &memory, Frame &frame,
                           std::uint32_t unit_sub, std::uint32_t desc_ptr,
                           std::uint32_t havok_handle, std::uint32_t out_state) {
    using enum Access;
    frame.open_frame();
    frame.save_ebx();
    Kept kept{};
    kept.unit_sub = frame.init_unit_sub_and_mask(unit_sub, havok_handle);
    kept.out_state = out_state;
    frame.save_ebp();
    const auto htbl = memory.load32(havok_table, havok_components_global);
    const auto hoff = frame.havok_entry_offset();
    const auto hdata = memory.load32(havok_data, htbl + 0x44u);
    const auto hentry = frame.havok_entry_addr(hoff, hdata);

    (void)memory.load8(desc_byte0, desc_ptr);
    memory.store32(store_out_0, kept.out_state, frame.ebp_reg());
    const auto a28 = memory.load32(arg_28, frame.slot(0x28u));
    memory.store32(store_out_18, kept.out_state + 0x18u, havok_handle);
    memory.store32(store_out_8, kept.out_state + 8u, a28);
    const auto d8 = memory.load32(desc_field_8, desc_ptr + 8u);
    memory.store32(store_out_c, kept.out_state + 0x0cu, d8);
    const auto dc = memory.load32(desc_field_c, desc_ptr + 0x0cu);
    const auto a2c = memory.load32(arg_2c, frame.slot(0x2cu));
    memory.store32(store_out_10, kept.out_state + 0x10u, dc);
    frame.clear_ecx();
    memory.store32(store_out_24, kept.out_state + 0x24u, a2c);
    const auto f30 = memory.load8(arg_flag_30, frame.slot(0x30u));
    const auto b0_word = frame.bool_flag_bit0(f30);
    memory.store32(store_out_14_zero, kept.out_state + 0x14u, 0u);
    frame.save_esi();
    const auto v74 = memory.load32(arg_vec_74_ptr, frame.slot(0x74u));
    memory.store32(store_out_1c, kept.out_state + 0x1cu, kept.unit_sub);
    memory.store32(store_out_20, kept.out_state + 0x20u, frame.xmm_bits(0u));
    memory.store32(store_out_14_b0, kept.out_state + 0x14u, b0_word);

    const auto f44 = memory.load8(arg_flag_44, frame.slot(0x44u));
    const bool set_b1 = frame.test_flag_byte(f44);
    const auto fl1 = memory.load32(load_flags_b1, kept.out_state + 0x14u);
    memory.store32(store_flags_b1, kept.out_state + 0x14u, frame.update_flag_bit(fl1, 0x02u, set_b1, 0));

    const auto f48 = memory.load8(arg_flag_48, frame.slot(0x48u));
    const bool set_b2 = frame.test_flag_byte(f48);
    const auto fl2 = memory.load32(load_flags_b2, kept.out_state + 0x14u);
    memory.store32(store_flags_b2, kept.out_state + 0x14u, frame.update_flag_bit(fl2, 0x04u, set_b2, 1));

    const auto f4c = memory.load8(arg_flag_4c, frame.slot(0x4cu));
    const bool set_b3 = frame.test_flag_byte(f4c);
    const auto fl3 = memory.load32(load_flags_b3, kept.out_state + 0x14u);
    memory.store32(store_flags_b3, kept.out_state + 0x14u, frame.update_flag_bit(fl3, 0x08u, set_b3, 2));

    const auto f50 = memory.load8(arg_flag_50, frame.slot(0x50u));
    const bool set_b4 = frame.test_flag_byte(f50);
    const auto fl4 = memory.load32(load_flags_b4, kept.out_state + 0x14u);
    const auto fl4_out = frame.update_flag_bit(fl4, 0x10u, set_b4, 3);
    memory.store32(store_flags_b4, kept.out_state + 0x14u, fl4_out);

    const auto hflags = memory.load32(havok_comp_flags, hentry + 4u);
    memory.store32(store_flags_b6, kept.out_state + 0x14u, frame.update_havok_bit6(hflags, fl4_out));

    frame.set_xmm0(memory.load32(arg_f54, frame.slot(0x54u)));
    memory.store32(store_out_130, kept.out_state + 0x130u, frame.xmm_bits(0u));
    frame.set_xmm0(memory.load32(arg_f58, frame.slot(0x58u)));
    memory.store32(store_out_134, kept.out_state + 0x134u, frame.xmm_bits(0u));

    const auto dst_dc = frame.set_ecx_out_off(kept.out_state, 0xdcu);
    const auto v5c = memory.load32(arg_vec_5c_ptr, frame.slot(0x5cu));
    memory.store32(store_dc_x, dst_dc, memory.load32(vec_5c_x, v5c));
    memory.store32(store_dc_y, dst_dc + 4u, memory.load32(vec_5c_y, v5c + 4u));
    memory.store32(store_dc_z, dst_dc + 8u, memory.load32(vec_5c_z, v5c + 8u));

    const auto v60 = memory.load32(arg_vec_60_ptr, frame.slot(0x60u));
    const auto v60x = memory.load32(vec_60_x, v60);
    const auto dst_e8 = frame.set_ecx_only(kept.out_state + 0xe8u);
    memory.store32(store_e8_x, dst_e8, v60x);
    memory.store32(store_e8_y, dst_e8 + 4u, memory.load32(vec_60_y, v60 + 4u));
    memory.store32(store_e8_z, dst_e8 + 8u, memory.load32(vec_60_z, v60 + 8u));

    const auto dst_f4 = frame.set_ecx_out_off(kept.out_state, 0xf4u);
    const auto v64 = memory.load32(arg_vec_64_ptr, frame.slot(0x64u));
    memory.store32(store_f4_x, dst_f4, memory.load32(vec_64_x, v64));
    memory.store32(store_f4_y, dst_f4 + 4u, memory.load32(vec_64_y, v64 + 4u));
    memory.store32(store_f4_z, dst_f4 + 8u, memory.load32(vec_64_z, v64 + 8u));

    const auto v68 = memory.load32(arg_vec_68_ptr, frame.slot(0x68u));
    const auto v68x = memory.load32(vec_68_x, v68);
    kept.axis_ptr = frame.set_axis_ptr(kept.out_state + 0x100u);
    memory.store32(store_100_x, kept.axis_ptr, v68x);
    memory.store32(store_100_y, kept.axis_ptr + 4u, memory.load32(vec_68_y, v68 + 4u));
    memory.store32(store_100_z, kept.axis_ptr + 8u, memory.load32(vec_68_z, v68 + 8u));

    const auto v70 = memory.load32(arg_vec_70_ptr, frame.slot(0x70u));
    const auto v70x = memory.load32(vec_70_x, v70);
    const auto dst_118 = frame.set_ecx_only(kept.out_state + 0x118u);
    memory.store32(store_118_x, dst_118, v70x);
    memory.store32(store_118_y, dst_118 + 4u, memory.load32(vec_70_y, v70 + 4u));
    const auto v70z = memory.load32(vec_70_z, v70 + 8u);
    const auto v6c = memory.load32(arg_vec_6c_ptr, frame.slot(0x6cu));
    memory.store32(store_118_z, dst_118 + 8u, v70z);

    const auto v6cx = memory.load32(vec_6c_x, v6c);
    frame.set_xmm0(memory.load32(load_default_step, default_step_addr));
    const auto dst_10c = frame.set_ecx_only(kept.out_state + 0x10cu);
    memory.store32(store_10c_x, dst_10c, v6cx);
    memory.store32(store_10c_y, dst_10c + 4u, memory.load32(vec_6c_y, v6c + 4u));
    memory.store32(store_10c_z, dst_10c + 8u, memory.load32(vec_6c_z, v6c + 8u));

    const auto v74x = memory.load32(vec_74_x, v74);
    const auto dst_124 = frame.set_eax_only(kept.out_state + 0x124u);
    memory.store32(store_124_x, dst_124, v74x);
    memory.store32(store_124_y, dst_124 + 4u, memory.load32(vec_74_y, v74 + 4u));
    const auto v74z = memory.load32(vec_74_z, v74 + 8u);
    const auto a78 = memory.load32(arg_78, frame.slot(0x78u));
    memory.store32(store_124_z, dst_124 + 8u, v74z);

    const auto zvec = memory.load32(load_zero_vec_ptr, zero_vec_global);
    memory.store32(store_out_14c, kept.out_state + 0x14cu, a78);
    const auto zvx = memory.load32(zero_vec_x, zvec);
    const auto dst_138 = frame.set_eax_only(kept.out_state + 0x138u);
    memory.store32(store_138_x, dst_138, zvx);
    memory.store32(store_138_y, dst_138 + 4u, memory.load32(zero_vec_y, zvec + 4u));
    const auto zvz = memory.load32(zero_vec_z, zvec + 8u);
    memory.store32(store_out_144, kept.out_state + 0x144u, frame.xmm_bits(0u));
    frame.zero_xmm0();
    memory.store32(store_138_z, dst_138 + 8u, zvz);
    memory.store32(store_out_148, kept.out_state + 0x148u, frame.xmm_bits(0u));
    memory.store8(store_out_4_zero, kept.out_state + 4u, 0u);

    const auto s68 = memory.load32(sub_field_68, kept.unit_sub + 0x68u);
    if (frame.is_none_68(s68)) { frame.finish_default(); return; }
    const auto s0 = memory.load32(sub_field_0, kept.unit_sub);
    if (frame.is_none_0(s0)) { frame.finish_default(); return; }
    const auto s6 = memory.load16(sub_field_6, kept.unit_sub + 6u);
    if (frame.is_none_6(s6)) { frame.finish_default(); return; }
    const auto f40 = memory.load8(arg_flag_40, frame.slot(0x40u));
    if (frame.flag40_nonzero(f40)) { frame.finish_default(); return; }

    (void)memory.load32(arg_28_for_1d5, frame.slot(0x28u));
    frame.call_1d5970(kept);

    frame.push_x87(memory.load32(load_ang_speed_x87, frame.slot(0x34u)));
    frame.set_xmm0_and_fabs(memory.load32(load_out_20, kept.out_state + 0x20u));
    frame.scale_vel_x1(memory.load32(load_vel_x, frame.slot(0x0cu)));
    memory.store32(store_scaled_vx, kept.out_state + 0x138u, frame.xmm_bits(1u));
    frame.scale_vel_x1(memory.load32(load_vel_y, frame.slot(0x10u)));
    frame.push_x87(memory.load32(load_ang_eps_x87, ang_epsilon_addr));
    memory.store32(store_scaled_vy, kept.out_state + 0x13cu, frame.xmm_bits(1u));
    frame.scale_vel_x1(memory.load32(load_vel_z, frame.slot(0x14u)));
    const bool below_eps = frame.compare_ang_eps();
    memory.store32(store_scaled_vz, kept.out_state + 0x140u, frame.xmm_bits(1u));
    if (below_eps) { frame.finish_default(); return; }

    frame.push_x87(memory.load32(reload_ang_speed_x87, frame.slot(0x34u)));
    const auto fwd_ptr = frame.set_ecx_out_off(kept.out_state, 0xf4u);
    memory.store32(store_rot_x_init, frame.slot(0x0cu), memory.load32(fwd_x_copy, fwd_ptr));
    memory.store32(store_rot_y_init, frame.slot(0x10u), memory.load32(fwd_y_copy, fwd_ptr + 4u));
    const auto gtime = memory.load32(game_time_ptr, game_time_global);
    frame.mul_x87(memory.load32(game_time_dt, gtime + 4u));
    const auto fz_c = memory.load32(fwd_z_copy, fwd_ptr + 8u);
    frame.set_xmm5(memory.load32(load_rot_y_1, frame.slot(0x10u)));
    frame.set_xmm4(memory.load32(axis_z_1, kept.axis_ptr + 8u));
    frame.dup_x87_at(0x1ee108u);
    memory.store32(store_rot_z_init, frame.slot(0x14u), fz_c);
    frame.compute_fsin();
    frame.rodrigues_x6_init(memory.load32(load_rot_z_1, frame.slot(0x14u)));
    frame.rodrigues_dot_y(memory.load32(axis_y_1, kept.axis_ptr + 4u));
    frame.rodrigues_dot_z(memory.load32(axis_z_2, kept.axis_ptr + 8u));
    frame.set_xmm1(memory.load32(load_rot_x_1, frame.slot(0x0cu)));
    const auto f3c = memory.load8(arg_flag_3c, frame.slot(0x3cu));
    frame.test_flag3c_and_dot_x_prep(f3c);
    frame.rodrigues_dot_x(memory.load32(axis_x_1, kept.axis_ptr));
    frame.rodrigues_one_and_cross_a(memory.load32(load_one_rodrigues, one_constant));
    frame.rodrigues_cross_b(memory.load32(axis_x_2, kept.axis_ptr));
    memory.store32(store_sin_val, frame.slot(0x44u), frame.spill_pop_x87());
    frame.compute_fcos();
    memory.store32(store_cos_val, frame.slot(0x34u), frame.spill_pop_x87());
    frame.rodrigues_after_cos(memory.load32(load_cos_1, frame.slot(0x34u)));
    frame.rodrigues_c1(memory.load32(axis_x_3, kept.axis_ptr));
    frame.rodrigues_c2(memory.load32(axis_y_2, kept.axis_ptr + 4u));
    frame.rodrigues_c3(memory.load32(axis_x_4, kept.axis_ptr));
    frame.rodrigues_c4(memory.load32(axis_z_3, kept.axis_ptr + 8u));
    frame.rodrigues_c5(memory.load32(axis_y_3, kept.axis_ptr + 4u));
    frame.rodrigues_c6(memory.load32(load_sin_1, frame.slot(0x44u)));
    frame.rodrigues_c7(memory.load32(axis_y_4, kept.axis_ptr + 4u));
    memory.store32(store_rot_x_out, frame.slot(0x0cu), frame.xmm_bits(1u));
    frame.rodrigues_y_out(memory.load32(load_cos_2, frame.slot(0x34u)));
    frame.rodrigues_z_out(memory.load32(axis_z_4, kept.axis_ptr + 8u));
    memory.store32(store_rot_y_out, frame.slot(0x10u), frame.xmm_bits(3u));
    memory.store32(store_rot_z_out, frame.slot(0x14u), frame.xmm_bits(2u));

    if (!frame.flag3c_zero()) {
        const auto f38 = memory.load8(arg_flag_38, frame.slot(0x38u));
        if (!frame.flag38_zero(f38)) {
            const auto des = memory.load32(arg_desired_ptr, frame.slot(0x6cu));
            frame.set_xmm0(memory.load32(fwd_y_dot, fwd_ptr + 4u));
            frame.dot_y(memory.load32(des_y_dot, des + 4u));
            frame.set_xmm1(memory.load32(fwd_z_dot, fwd_ptr + 8u));
            frame.dot_z(memory.load32(des_z_dot, des + 8u));
            frame.set_xmm1(memory.load32(des_x_dot, des));
            frame.dot_x(memory.load32(fwd_x_dot, fwd_ptr));
            const bool dot_ok = frame.compare_dot_half(memory.load32(load_half_dot, half_constant));
            memory.store32(store_dot_fwd, frame.slot(0x34u), frame.xmm_bits(0u));
            if (dot_ok) {
                frame.set_xmm0(memory.load32(fwd_z_c1, fwd_ptr + 8u));
                frame.set_xmm1(memory.load32(des_z_c1, des + 8u));
                frame.cross_step1(memory.load32(fwd_y_c1, fwd_ptr + 4u));
                frame.cross_step2(memory.load32(des_y_c1, des + 4u));
                frame.set_xmm4(memory.load32(fwd_x_c1, fwd_ptr));
                frame.cross_step3(memory.load32(des_z_c2, des + 8u));
                frame.set_xmm5(memory.load32(des_x_c1, des));
                frame.cross_step4(memory.load32(fwd_y_c2, fwd_ptr + 4u));
                frame.set_xmm7(memory.load32(des_z_c3, des + 8u));
                frame.cross_step5(memory.load32(rot_x_c1, frame.slot(0x0cu)));
                frame.set_xmm1(memory.load32(fwd_z_c2, fwd_ptr + 8u));
                frame.cross_step6(memory.load32(des_x_c2, des));
                frame.set_xmm1(memory.load32(fwd_x_c2, fwd_ptr));
                frame.cross_step7(memory.load32(des_y_c2, des + 4u));
                frame.set_xmm1(memory.load32(des_z_c4, des + 8u));
                frame.cross_step8();
                frame.cross_step9(memory.load32(des_y_c3, des + 4u));
                frame.set_xmm1(memory.load32(des_x_c3, des));
                frame.cross_step10();
                frame.set_xmm1(memory.load32(des_x_c4, des));
                frame.cross_step11();
                memory.store32(store_tmp_44, frame.slot(0x44u), frame.xmm_bits(1u));
                frame.set_xmm1(memory.load32(des_y_c4, des + 4u));
                frame.cross_step12(memory.load32(rot_x_c2, frame.slot(0x0cu)));
                memory.store32(store_cross_y, frame.slot(0x1cu), frame.xmm_bits(7u));
                frame.cross_step13(memory.load32(reload_tmp_44, frame.slot(0x44u)));
                frame.set_xmm1_and_clear_dl(memory.load32(reload_dot_fwd_1, frame.slot(0x34u)));
                const bool high_align = frame.compare_align_thresh(memory.load32(load_align_thresh, align_threshold_addr));
                memory.store32(store_cross_z, frame.slot(0x20u), frame.xmm_bits(7u));
                if (high_align) {
                    frame.rot_dot_y(memory.load32(des_y_d2, des + 4u));
                    frame.set_xmm1(memory.load32(des_x_d2, des));
                    frame.rot_dot_x(memory.load32(rot_x_d2, frame.slot(0x0cu)));
                    frame.set_xmm3(memory.load32(des_z_d2, des + 8u));
                    frame.rot_dot_z(memory.load32(reload_dot_fwd_2, frame.slot(0x34u)));
                }
                frame.side_s1_a(memory.load32(axis_z_s1, kept.axis_ptr + 8u));
                frame.side_s1_b(memory.load32(axis_y_s1, kept.axis_ptr + 4u));
                frame.side_s1_c(memory.load32(axis_x_s1, kept.axis_ptr));
                frame.set_xmm0(memory.load32(axis_z_s2, kept.axis_ptr + 8u));
                frame.side_s2_a(memory.load32(load_cross_z, frame.slot(0x20u)));
                frame.set_xmm2(memory.load32(axis_y_s2, kept.axis_ptr + 4u));
                frame.side_s2_b(memory.load32(load_cross_y, frame.slot(0x1cu)));
                const bool snap = frame.side_s2_finish(memory.load32(axis_x_s2, kept.axis_ptr));
                if (snap) {
                    const auto sx = memory.load32(des_x_snap, des);
                    const auto sy = memory.load32(des_y_snap, des + 4u);
                    const auto sz = memory.load32(des_z_snap, des + 8u);
                    const auto fls = memory.load32(load_flags_snap, kept.out_state + 0x14u);
                    memory.store32(store_snap_x, fwd_ptr, sx);
                    const auto fls_out = frame.snap_pop_esi_or_pop_ebp(fls);
                    memory.store32(store_flags_snap, kept.out_state + 0x14u, fls_out);
                    memory.store32(store_snap_y, fwd_ptr + 4u, sy);
                    memory.store32(store_snap_z, fwd_ptr + 8u, sz);
                    frame.finish_snap();
                    return;
                }
            }
        }
    }

    const auto rx = memory.load32(rot_x_keep, frame.slot(0x0cu));
    const auto ry = memory.load32(rot_y_keep, frame.slot(0x10u));
    const auto rz = memory.load32(rot_z_keep, frame.slot(0x14u));
    memory.store32(store_keep_x, fwd_ptr, rx);
    memory.store32(store_keep_y, fwd_ptr + 4u, ry);
    memory.store32(store_keep_z, fwd_ptr + 8u, rz);
    frame.finish_default();
}

} // namespace halo2::native_character_physics_input
