#pragma once
// Native TU1.5 unit facing-angle clamp (CDF30).
// Checks unit facing-limit flags (primary or alternate mode), builds the unit's
// reference basis (BBFF0, optional up-plane projection + 30BD0 / 11F9C0, and
// 144BF0), projects the requested direction into yaw/pitch via FPATAN, clamps
// both angles against the unit's limits, and reconstructs the clamped direction
// via FCOS/FSIN when modified.
#include <cstdint>

namespace halo2::native_unit_facing_clamp {

inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t zero_constant = 0x46a0e8u;
inline constexpr std::uint32_t basis_hint_global = 0x474ce8u;
inline constexpr std::uint32_t handle_mask = 0xffffu;

enum class Access {
    objects_table,
    objects_data,
    unit_entry,
    unit_sub_offset,
    arg_use_alt_1,
    sub_flags_byte,
    init_changed_flag,
    arg_use_alt_2,
    load_fwd_z,
    load_fwd_y,
    load_up_x,
    load_up_y,
    load_up_z,
    store_up_z,
    reload_up_z,
    store_up_y,
    reload_up_y,
    load_fwd_x,
    store_up_x,
    reload_up_x,
    store_proj_x,
    store_proj_y,
    store_proj_z,
    load_zero_proj,
    load_basis_hint,
    arg_out_dir,
    load_dir_y,
    load_dir_z,
    load_m02,
    load_m01,
    load_dir_x,
    load_m00,
    load_m11,
    store_local_x,
    load_m12,
    load_m10,
    store_local_y,
    push_local_y_yaw,
    push_local_x_yaw,
    load_m22,
    load_m21,
    load_m20,
    store_local_z,
    store_yaw,
    push_local_z_pitch,
    push_local_y_pitch_1,
    mul_local_y_pitch_2,
    push_local_x_pitch_1,
    mul_local_x_pitch_2,
    store_pitch,
    push_yaw_min_cmp,
    push_limit_yaw_min,
    load_limit_yaw_min_val,
    load_yaw_max_cmp,
    load_limit_yaw_max_cmp,
    load_limit_yaw_max_val,
    store_clamped_yaw,
    set_changed_yaw,
    load_limit_pitch_min,
    load_pitch_cmp,
    store_clamped_pitch_min,
    set_changed_pitch_min,
    load_limit_pitch_max_cmp,
    load_limit_pitch_max_val,
    store_clamped_pitch_max,
    set_changed_pitch_max,
    check_changed_flag,
    push_pitch_cos,
    push_yaw_cos,
    push_yaw_sin,
    push_pitch_sin,
    load_m20_recon,
    load_m10_recon,
    load_m00_recon,
    store_out_x,
    load_m21_recon,
    load_m11_recon,
    load_m01_recon,
    store_out_y,
    load_m22_recon,
    load_m12_recon,
    load_m02_recon,
    store_out_z,
    load_changed_return,
    count,
};

struct Kept {
    std::uint32_t unit{};
    std::uint32_t limits{};
    std::uint32_t fwd_slot{};
    std::uint32_t up_slot{};
};

template<class Memory, class Frame>
void clamp_facing(Memory &memory, Frame &frame, std::uint32_t unit_handle) {
    using enum Access;
    frame.open_frame();
    const auto objects = memory.load32(objects_table, objects_global);
    const auto obj_data = memory.load32(objects_data, objects + 0x44u);
    const auto obj_off = frame.unit_header_offset(unit_handle);
    frame.save_ebx();
    Kept kept{};
    kept.unit = memory.load32(unit_entry, obj_data + obj_off * 4u + 8u);
    const auto sub_off = memory.load16(unit_sub_offset, kept.unit + 0x33eu);
    const auto alt_flag = memory.load8(arg_use_alt_1, frame.slot(0x5cu));
    const auto sub = frame.compute_sub_and_test_alt(kept.unit, sub_off, alt_flag);
    const auto sflags = memory.load8(sub_flags_byte, sub);
    frame.save_ebp();
    memory.store8(init_changed_flag, frame.slot(0x0bu), 0u);

    kept.limits = frame.select_mode(sub, sflags);
    if (!frame.clamp_enabled()) {
        (void)memory.load8(load_changed_return, frame.slot(0x0bu));
        frame.finish_primary();
        return;
    }

    frame.save_esi_edi_and_bbff0(kept);
    const auto alt2 = memory.load8(arg_use_alt_2, frame.slot(0x68u));
    if (frame.wants_projection(alt2)) {
        const auto fz = memory.load32(load_fwd_z, frame.slot(0x1cu));
        const auto fy = memory.load32(load_fwd_y, frame.slot(0x18u));
        const auto up_base = frame.up_vector_addr(kept.unit);
        const auto ux = memory.load32(load_up_x, up_base);
        const auto uy = memory.load32(load_up_y, up_base + 4u);
        const auto uz = memory.load32(load_up_z, up_base + 8u);
        frame.proj_init(fz, fy);
        memory.store32(store_up_z, frame.slot(0x28u), uz);
        const auto uz_r = memory.load32(reload_up_z, frame.slot(0x28u));
        frame.proj_step1(uz_r);
        memory.store32(store_up_y, frame.slot(0x24u), uy);
        const auto uy_r = memory.load32(reload_up_y, frame.slot(0x24u));
        frame.proj_step2(uy_r);
        const auto fx = memory.load32(load_fwd_x, frame.slot(0x14u));
        frame.proj_step3(fx);
        memory.store32(store_up_x, frame.slot(0x20u), ux);
        const auto ux_r = memory.load32(reload_up_x, frame.slot(0x20u));
        frame.proj_finish(ux_r, kept);

        memory.store32(store_proj_x, frame.slot(0x14u), frame.xmm_bits(4u));
        memory.store32(store_proj_y, frame.slot(0x18u), frame.xmm_bits(1u));
        memory.store32(store_proj_z, frame.slot(0x1cu), frame.xmm_bits(2u));
        frame.normalize_30bd0(kept);
        const auto zero_b = memory.load32(load_zero_proj, zero_constant);
        if (frame.projected_length_is_zero(zero_b)) {
            frame.fallback_11f9c0_and_30bd0(kept);
        }
    }

    (void)memory.load32(load_basis_hint, basis_hint_global);
    frame.build_basis_144bf0(kept);

    const auto out_dir = memory.load32(arg_out_dir, frame.slot(0x64u));
    const auto dy = memory.load32(load_dir_y, out_dir + 4u);
    const auto dz = memory.load32(load_dir_z, out_dir + 8u);
    const auto m02 = memory.load32(load_m02, frame.slot(0x38u));
    const auto m01 = memory.load32(load_m01, frame.slot(0x34u));
    const auto dx = memory.load32(load_dir_x, out_dir);
    frame.dot_row0_a(dy, dz, m02, m01, dx);
    const auto m00 = memory.load32(load_m00, frame.slot(0x30u));
    const auto lx = frame.dot_row0_b(m00);
    const auto m11 = memory.load32(load_m11, frame.slot(0x40u));
    memory.store32(store_local_x, frame.slot(0x20u), lx);

    const auto m12 = memory.load32(load_m12, frame.slot(0x44u));
    frame.dot_row1_a(m11, m12);
    const auto m10 = memory.load32(load_m10, frame.slot(0x3cu));
    const auto ly = frame.dot_row1_b(m10);
    memory.store32(store_local_y, frame.slot(0x24u), ly);

    frame.push_x87(memory.load32(push_local_y_yaw, frame.slot(0x24u)));
    frame.push_x87(memory.load32(push_local_x_yaw, frame.slot(0x20u)));
    const auto m22 = memory.load32(load_m22, frame.slot(0x50u));
    frame.fpatan_and_row2_a(m22);
    const auto m21 = memory.load32(load_m21, frame.slot(0x4cu));
    frame.dot_row2_b(m21);
    const auto m20 = memory.load32(load_m20, frame.slot(0x48u));
    const auto lz = frame.dot_row2_c(m20);
    memory.store32(store_local_z, frame.slot(0x28u), lz);

    frame.pop_edi_esi();
    const auto yaw_bits = frame.spill_x87();
    memory.store32(store_yaw, frame.slot(0x0cu), yaw_bits);
    frame.pop_x87();

    frame.push_x87(memory.load32(push_local_z_pitch, frame.slot(0x20u)));
    frame.push_x87(memory.load32(push_local_y_pitch_1, frame.slot(0x1cu)));
    frame.mul_x87(memory.load32(mul_local_y_pitch_2, frame.slot(0x1cu)));
    frame.push_x87(memory.load32(push_local_x_pitch_1, frame.slot(0x18u)));
    frame.mul_x87(memory.load32(mul_local_x_pitch_2, frame.slot(0x18u)));
    frame.finish_pitch_fpatan();
    const auto pitch_bits = frame.spill_x87();
    memory.store32(store_pitch, frame.slot(0x10u), pitch_bits);
    frame.pop_x87();

    // Clamp yaw against [limits+0, limits+4]
    frame.push_x87(memory.load32(push_yaw_min_cmp, frame.slot(0x0cu)));
    frame.push_x87(memory.load32(push_limit_yaw_min, kept.limits));
    if (frame.yaw_below_min()) {
        const auto ymin = memory.load32(load_limit_yaw_min_val, kept.limits);
        frame.set_xmm0(ymin);
        memory.store32(store_clamped_yaw, frame.slot(0x0cu), frame.xmm_bits(0u));
        memory.store8(set_changed_yaw, frame.slot(0x0bu), 1u);
    } else {
        const auto yval = memory.load32(load_yaw_max_cmp, frame.slot(0x0cu));
        const auto ymax_cmp = memory.load32(load_limit_yaw_max_cmp, kept.limits + 4u);
        if (frame.yaw_above_max(yval, ymax_cmp)) {
            const auto ymax = memory.load32(load_limit_yaw_max_val, kept.limits + 4u);
            frame.set_xmm0(ymax);
            memory.store32(store_clamped_yaw, frame.slot(0x0cu), frame.xmm_bits(0u));
            memory.store8(set_changed_yaw, frame.slot(0x0bu), 1u);
        }
    }

    // Clamp pitch against [limits+8, limits+12]
    const auto pmin = memory.load32(load_limit_pitch_min, kept.limits + 8u);
    const auto pval = memory.load32(load_pitch_cmp, frame.slot(0x10u));
    bool reconstruct = true;
    if (frame.pitch_below_min(pmin, pval)) {
        frame.assign_pitch_min();
        memory.store32(store_clamped_pitch_min, frame.slot(0x10u), frame.xmm_bits(0u));
        memory.store8(set_changed_pitch_min, frame.slot(0x0bu), 1u);
    } else {
        const auto pmax_cmp = memory.load32(load_limit_pitch_max_cmp, kept.limits + 0x0cu);
        if (frame.pitch_above_max(pmax_cmp)) {
            const auto pmax = memory.load32(load_limit_pitch_max_val, kept.limits + 0x0cu);
            frame.set_xmm0(pmax);
            memory.store32(store_clamped_pitch_max, frame.slot(0x10u), frame.xmm_bits(0u));
            memory.store8(set_changed_pitch_max, frame.slot(0x0bu), 1u);
        } else {
            const auto chg = memory.load8(check_changed_flag, frame.slot(0x0bu));
            if (!frame.was_yaw_changed(chg)) {
                reconstruct = false;
                frame.finish_unchanged();
                return;
            }
        }
    }

    if (reconstruct) {
        frame.push_and_fcos(memory.load32(push_pitch_cos, frame.slot(0x10u)));
        frame.push_and_fcos(memory.load32(push_yaw_cos, frame.slot(0x0cu)));
        frame.mul_top_with_st1();
        frame.push_and_fsin(memory.load32(push_yaw_sin, frame.slot(0x0cu)));
        frame.mul_top_with_st2();
        frame.push_and_fsin(memory.load32(push_pitch_sin, frame.slot(0x10u)));

        // World X
        frame.push_x87_mul_st1(memory.load32(load_m20_recon, frame.slot(0x40u)));
        frame.push_st2_at(0xce1d3u);
        frame.mul_add_pop(memory.load32(load_m10_recon, frame.slot(0x34u)));
        frame.push_x87_mul_st4_add_pop(memory.load32(load_m00_recon, frame.slot(0x28u)));
        memory.store32(store_out_x, out_dir, frame.spill_x87());
        frame.pop_x87();

        // World Y
        frame.push_x87_mul_st1(memory.load32(load_m21_recon, frame.slot(0x44u)));
        frame.push_st2_at(0xce1ebu);
        frame.mul_add_pop(memory.load32(load_m11_recon, frame.slot(0x38u)));
        frame.push_x87_mul_st4_add_pop(memory.load32(load_m01_recon, frame.slot(0x2cu)));
        memory.store32(store_out_y, out_dir + 4u, frame.spill_x87());
        frame.pop_x87();

        // World Z
        frame.mul_x87(memory.load32(load_m22_recon, frame.slot(0x48u)));
        frame.swap_top_c1();
        frame.mul_add_pop(memory.load32(load_m12_recon, frame.slot(0x3cu)));
        frame.push_x87_mul_st2_add_pop(memory.load32(load_m02_recon, frame.slot(0x30u)));
        memory.store32(store_out_z, out_dir + 8u, frame.spill_x87());
        frame.pop_x87();
        frame.pop_c1_pair();
    }

    (void)memory.load8(load_changed_return, frame.slot(0x0bu));
    frame.finish_primary();
}

} // namespace halo2::native_unit_facing_clamp
