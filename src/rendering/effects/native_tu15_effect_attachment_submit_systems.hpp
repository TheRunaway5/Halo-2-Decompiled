#pragma once
// Native TU1.5 effect attachment submission (17C710).
// Iterates event parts on an active effect datum, filters lens flare ('lens'),
// light volume ('MGS2'), and dynamic light ('tdtl') attachments, walks effect
// locations via 17DCE0, transforms pos/forward/up through the optional node
// matrix from 17DD50, evaluates lifetime scale/color attenuation, and submits
// each attachment via 3E9B0+2DB80, 42840, or C6120.
#include <cstdint>

namespace halo2::native_effect_attachment_submit {

inline constexpr std::uint32_t tags_global = 0x4f0414u;
inline constexpr std::uint32_t owner_object_global = 0x4c66f8u;
inline constexpr std::uint32_t default_color_global = 0x474c2cu;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t tag_lens = 0x6c656e73u;
inline constexpr std::uint32_t tag_mgs2 = 0x4d475332u;
inline constexpr std::uint32_t tag_tdtl = 0x7464746cu;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;
inline constexpr std::uint32_t event_stride = 0x38u;
inline constexpr std::uint32_t part_stride = 0x38u;
inline constexpr std::uint32_t max_lens_count = 0x40u;

enum class Access {
    tags_base_1,
    arg_effect_datum,
    effect_tag_datum,
    effect_event_idx,
    effect_def_ptr,
    events_data_ptr,
    event_part_count,
    save_effect_def,
    save_event_ptr,
    save_lens_count_init,
    save_part_idx_init,
    init_part_off,
    reload_effect_def,
    load_part_off_1,
    event_parts_data,
    part_tag_group_1,
    part_tag_datum_1,
    part_loc_idx,
    effect_loc_count,
    effect_loc_handle,
    effect_owner_obj,
    store_loc_handle,
    global_owner_obj,
    store_loc_mode_1,
    store_loc_mode_2,
    load_loc_mode_1,
    loc_pos_x,
    store_pos_x_1,
    loc_pos_y,
    loc_pos_z,
    store_pos_y_1,
    store_pos_z_1,
    load_one_1,
    loc_fwd_x,
    store_fwd_x_1,
    loc_fwd_y,
    loc_fwd_z,
    store_fwd_y_1,
    store_fwd_z_1,
    loc_up_x,
    store_up_x_1,
    loc_up_y,
    loc_up_z,
    store_up_y_1,
    load_def_color_ptr,
    store_up_z_1,
    def_color_r,
    store_color_r_1,
    def_color_g,
    def_color_b,
    store_color_b_1,
    part_flags_30,
    store_scale_init,
    store_color_g_1,
    effect_scale_6c,
    store_scale_6c,
    part_flags_34,
    effect_scale_70,
    load_scale_mul,
    store_scale_mul,
    loc_node_idx,
    mat_scale,
    load_one_2,
    load_pos_x_mat,
    load_pos_y_mat,
    load_pos_z_mat,
    mat_m20,
    mat_m10,
    mat_m00,
    mat_tx,
    mat_m21,
    store_pos_x_mat,
    mat_m11,
    mat_m01,
    mat_ty,
    store_pos_y_mat,
    mat_m22,
    mat_m12,
    mat_m02,
    load_fwd_x_pre,
    mat_tz,
    store_pos_z_mat,
    load_fwd_y_1,
    store_tmp_fwd_y,
    mat_m10_fwd,
    store_tmp_fwd_x,
    load_fwd_z_1,
    load_fwd_x_mul,
    load_up_x_pre,
    load_fwd_y_2,
    mat_m11_fwd,
    mat_m21_fwd,
    mat_m22_fwd,
    load_tmp_fwd_x,
    store_fwd_x_mat,
    store_fwd_y_mat,
    load_tmp_fwd_y,
    load_up_y_pre,
    store_fwd_z_mat,
    load_up_x_1,
    store_tmp_up_x,
    load_up_z_1,
    store_tmp_up_y,
    mat_m10_up,
    mat_m20_up,
    load_up_y_2,
    mat_m21_up,
    store_up_x_mat,
    mat_m11_up,
    mat_m22_up,
    load_tmp_up_y,
    load_tmp_up_x,
    store_up_z_mat,
    load_one_3,
    store_up_y_mat,
    part_tag_group_2,
    lens_duration,
    lens_tag_datum,
    lens_age,
    tags_base_lens,
    lens_tag_ptr,
    lens_func_id,
    load_one_lens,
    load_scale_lens,
    store_scale_lens,
    load_scale_submit_lens,
    arg_effect_idx,
    effect_48_lens,
    part_tag_datum_lens,
    load_lens_count_inc,
    reload_event_ptr,
    store_lens_count_inc,
    mgs2_duration,
    mgs2_tag_datum,
    tags_base_mgs2,
    mgs2_tag_ptr,
    mgs2_block_count,
    mgs2_block_ptr,
    mgs2_block_flags,
    mgs2_age,
    load_color_r_mgs2,
    store_color_r_mgs2,
    load_color_g_mgs2,
    load_color_b_mgs2,
    store_color_g_mgs2,
    store_color_b_mgs2,
    load_scale_mgs2,
    part_tag_datum_mgs2,
    effect_48_mgs2,
    tdtl_duration,
    tdtl_age,
    tdtl_duration_2,
    effect_48_tdtl,
    part_tag_datum_tdtl,
    load_loc_mode_next,
    load_part_idx_step,
    load_part_off_step,
    event_part_count_step,
    store_part_idx_step,
    store_part_off_step,
    count,
};

struct Kept {
    std::uint32_t effect = 0;
    std::uint32_t event_ptr = 0;
    std::uint32_t part_ptr = 0;
    std::uint32_t lens_count = 0;
};

template<class Boundary>
void submit_effect_attachments(Boundary &b) {
    using enum Access;
    Kept kept{};
    b.prologue(kept);

    const std::uint32_t tags_base = b.read4(tags_base_1, tags_global);
    b.save_ebp();
    kept.effect = b.read4(arg_effect_datum, b.slot(0x9cu));
    const std::uint32_t tag_datum = b.read4(effect_tag_datum, kept.effect + 4u);
    b.save_esi_edi();
    const std::uint32_t ev_idx = b.read2(effect_event_idx, kept.effect + 0x5cu);
    const std::uint32_t ev_off = b.event_offset(ev_idx);
    const std::uint32_t tag_off = b.tag_entry_offset(tag_datum);
    std::uint32_t effect_def = b.read4(effect_def_ptr, tags_base + tag_off + 8u);
    const std::uint32_t events_data = b.read4(events_data_ptr, effect_def + 0x18u);
    const std::uint32_t part_count = b.read4(event_part_count, events_data + ev_off + 0x18u);
    kept.event_ptr = b.add_edi_edx(ev_off, events_data);
    const bool has_parts = b.zero_esi_and_check_parts(part_count, kept);
    b.write4(save_effect_def, b.slot(0x58u), effect_def);
    b.write4(save_event_ptr, b.slot(0x68u), kept.event_ptr);
    b.write4(save_lens_count_init, b.slot(0x20u), 0u);
    b.write4(save_part_idx_init, b.slot(0x50u), 0u);

    if (!has_parts) {
        b.hit_no_parts();
        b.epilogue(false);
        return;
    }

    b.save_ebx();
    b.write4(init_part_off, b.slot(0x20u), 0u);

    bool first_part = true;
    for (;;) {
        if (!first_part) {
            effect_def = b.read4(reload_effect_def, b.slot(0x5cu));
            b.lea_ebx_nop();
        }
        first_part = false;

        const std::uint32_t part_off = b.read4(load_part_off_1, b.slot(0x20u));
        const std::uint32_t parts_data = b.read4(event_parts_data, kept.event_ptr + 0x1cu);
        kept.part_ptr = b.add_ebx_eax(parts_data, part_off);
        const std::uint32_t tag_group = b.read4(part_tag_group_1, kept.part_ptr + 0xcu);

        bool matched_group = false;
        if (b.cmp_equal(tag_group, tag_lens)) {
            b.hit_part_tag_lens();
            matched_group = true;
        } else if (b.cmp_equal(tag_group, tag_mgs2)) {
            b.hit_part_tag_mgs2();
            matched_group = true;
        } else if (b.cmp_equal(tag_group, tag_tdtl)) {
            b.hit_part_tag_tdtl();
            matched_group = true;
        } else {
            b.hit_part_tag_other();
        }

        if (matched_group) {
            const std::uint32_t part_datum = b.read4(part_tag_datum_1, kept.part_ptr + 0x10u);
            if (b.is_none(part_datum)) {
                b.hit_part_datum_none();
            } else {
                const std::uint32_t loc_idx_raw = b.read2(part_loc_idx, kept.part_ptr + 4u);
                if (b.test_i16_neg(loc_idx_raw)) {
                    b.hit_loc_idx_neg();
                } else {
                    const std::uint32_t loc_count = b.read4(effect_loc_count, effect_def + 0xcu);
                    const std::uint32_t loc_idx = b.sx16_eax(loc_idx_raw);
                    if (!b.cmp_signed_lt(loc_idx, loc_count)) {
                        b.hit_loc_idx_oob();
                    } else {
                        const std::uint32_t loc_handle = b.read4(effect_loc_handle, kept.effect + 0x7cu + loc_idx * 4u);
                        const std::uint32_t owner_obj = b.read4(effect_owner_obj, kept.effect + 0x58u);
                        const bool owner_none = b.is_none(owner_obj);
                        b.write4(store_loc_handle, b.slot(0x50u), loc_handle);

                        bool mode_is_one = false;
                        if (owner_none) {
                            b.hit_owner_obj_none();
                        } else {
                            const std::uint32_t g_owner = b.read4(global_owner_obj, owner_object_global);
                            if (!b.cmp_equal(g_owner, owner_obj)) {
                                b.hit_owner_obj_mismatch();
                            } else {
                                const bool is_zero = b.call_158290(kept);
                                b.write4(store_loc_mode_1, b.slot(0x34u), 1u);
                                if (is_zero) {
                                    b.hit_mode_158290_zero();
                                    mode_is_one = true;
                                } else {
                                    b.hit_mode_158290_nonzero();
                                }
                            }
                        }
                        if (!mode_is_one) {
                            b.write4(store_loc_mode_2, b.slot(0x34u), 2u);
                        }

                        const std::uint32_t mode0 = b.read4(load_loc_mode_1, b.slot(0x34u));
                        std::uint32_t part_loc = b.call_17dce0_first(mode0, kept);
                        if (!b.test_dword_nz(part_loc)) {
                            b.hit_loc_first_null();
                        } else {
                            for (;;) {
                                const std::uint32_t p_pos = b.lea_edx_pos(part_loc);
                                const std::uint32_t px = b.read4(loc_pos_x, p_pos);
                                b.write4(store_pos_x_1, b.slot(0x38u), px);
                                const std::uint32_t py = b.read4(loc_pos_y, p_pos + 4u);
                                const std::uint32_t pz = b.read4(loc_pos_z, p_pos + 8u);
                                b.write4(store_pos_y_1, b.slot(0x3cu), py);
                                b.write4(store_pos_z_1, b.slot(0x40u), pz);
                                (void)b.read4(load_one_1, one_constant);

                                const std::uint32_t p_fwd = b.lea_ecx_fwd(part_loc);
                                const std::uint32_t fx = b.read4(loc_fwd_x, p_fwd);
                                b.write4(store_fwd_x_1, b.slot(0x14u), fx);
                                const std::uint32_t fy = b.read4(loc_fwd_y, p_fwd + 4u);
                                const std::uint32_t fz = b.read4(loc_fwd_z, p_fwd + 8u);
                                b.write4(store_fwd_y_1, b.slot(0x18u), fy);
                                b.write4(store_fwd_z_1, b.slot(0x1cu), fz);

                                const std::uint32_t p_up = b.lea_edx_up(part_loc);
                                const std::uint32_t ux = b.read4(loc_up_x, p_up);
                                b.write4(store_up_x_1, b.slot(0x28u), ux);
                                const std::uint32_t uy = b.read4(loc_up_y, p_up + 4u);
                                const std::uint32_t uz = b.read4(loc_up_z, p_up + 8u);
                                b.write4(store_up_y_1, b.slot(0x2cu), uy);
                                const std::uint32_t dcol_raw = b.read4(load_def_color_ptr, default_color_global);
                                const std::uint32_t dcol = b.add_ecx_4(dcol_raw);
                                b.write4(store_up_z_1, b.slot(0x30u), uz);
                                const std::uint32_t cr = b.read4(def_color_r, dcol);
                                b.write4(store_color_r_1, b.slot(0x44u), cr);
                                const std::uint32_t cg = b.read4(def_color_g, dcol + 4u);
                                const std::uint32_t cb = b.read4(def_color_b, dcol + 8u);
                                b.write4(store_color_b_1, b.slot(0x4cu), cb);

                                const std::uint32_t fl30 = b.read1(part_flags_30, kept.part_ptr + 0x30u);
                                const bool has_fl30 = b.test_bit5_byte(fl30);
                                b.write4(store_scale_init, b.slot(0x10u), b.xmm_bits(0));
                                b.write4(store_color_g_1, b.slot(0x48u), cg);
                                if (has_fl30) {
                                    b.hit_scale_flag_set();
                                    const std::uint32_t s6c = b.read4(effect_scale_6c, kept.effect + 0x6cu);
                                    b.write4(store_scale_6c, b.slot(0x10u), s6c);
                                } else {
                                    b.hit_scale_flag_clear();
                                }

                                const std::uint32_t fl34 = b.read1(part_flags_34, kept.part_ptr + 0x34u);
                                if (b.test_bit5_byte(fl34)) {
                                    b.hit_mul_flag_set();
                                    const std::uint32_t s70 = b.read4(effect_scale_70, kept.effect + 0x70u);
                                    const std::uint32_t cur_s = b.read4(load_scale_mul, b.slot(0x10u));
                                    b.write4(store_scale_mul, b.slot(0x10u), b.mul_xmm1_f32(s70, cur_s));
                                } else {
                                    b.hit_mul_flag_clear();
                                }

                                const std::uint32_t node_raw = b.read2(loc_node_idx, part_loc + 2u);
                                if (b.node_is_none(node_raw)) {
                                    b.hit_node_none();
                                } else {
                                    b.call_17dd50(kept);
                                    const std::uint32_t mscale = b.read4(mat_scale, b.slot(0x70u));
                                    const std::uint32_t one2 = b.read4(load_one_2, one_constant);
                                    const bool scale_ne1 = b.ucomiss_scale_ne_one(mscale, one2);
                                    (void)b.read4(load_pos_x_mat, b.slot(0x38u));
                                    (void)b.read4(load_pos_y_mat, b.slot(0x3cu));
                                    (void)b.read4(load_pos_z_mat, b.slot(0x40u));
                                    b.scale_pos_if_needed(scale_ne1);

                                    // Transform pos, fwd, up through 3x3 + translation matrix.
                                    (void)b.read4(mat_m20, b.slot(0x8cu));
                                    (void)b.read4(mat_m10, b.slot(0x80u));
                                    (void)b.read4(mat_m00, b.slot(0x74u));
                                    (void)b.read4(mat_tx, b.slot(0x98u));
                                    (void)b.read4(mat_m21, b.slot(0x90u));
                                    b.write4(store_pos_x_mat, b.slot(0x38u), b.xmm_bits(2));
                                    (void)b.read4(mat_m11, b.slot(0x84u));
                                    (void)b.read4(mat_m01, b.slot(0x78u));
                                    (void)b.read4(mat_ty, b.slot(0x9cu));
                                    b.write4(store_pos_y_mat, b.slot(0x3cu), b.xmm_bits(6));
                                    (void)b.read4(mat_m22, b.slot(0x94u));
                                    (void)b.read4(mat_m12, b.slot(0x88u));
                                    (void)b.read4(mat_m02, b.slot(0x7cu));
                                    (void)b.read4(load_fwd_x_pre, b.slot(0x14u));
                                    (void)b.read4(mat_tz, b.slot(0xa0u));
                                    b.write4(store_pos_z_mat, b.slot(0x40u), b.xmm_bits(6));

                                    (void)b.read4(load_fwd_y_1, b.slot(0x18u));
                                    b.write4(store_tmp_fwd_y, b.slot(0x58u), b.xmm_bits(6));
                                    (void)b.read4(mat_m10_fwd, b.slot(0x80u));
                                    b.write4(store_tmp_fwd_x, b.slot(0x64u), b.xmm_bits(0));
                                    (void)b.read4(load_fwd_z_1, b.slot(0x1cu));
                                    (void)b.read4(load_fwd_x_mul, b.slot(0x14u));
                                    (void)b.read4(load_up_x_pre, b.slot(0x28u));
                                    (void)b.read4(load_fwd_y_2, b.slot(0x18u));
                                    (void)b.read4(mat_m11_fwd, b.slot(0x84u));
                                    (void)b.read4(mat_m21_fwd, b.slot(0x90u));
                                    (void)b.read4(mat_m22_fwd, b.slot(0x94u));
                                    (void)b.read4(load_tmp_fwd_x, b.slot(0x64u));
                                    b.write4(store_fwd_x_mat, b.slot(0x14u), b.xmm_bits(7));
                                    b.fwd_finish_y();
                                    b.write4(store_fwd_y_mat, b.slot(0x18u), b.xmm_bits(6));
                                    (void)b.read4(load_tmp_fwd_y, b.slot(0x58u));
                                    (void)b.read4(load_up_y_pre, b.slot(0x2cu));
                                    b.fwd_finish_z();
                                    b.write4(store_fwd_z_mat, b.slot(0x1cu), b.xmm_bits(0));

                                    (void)b.read4(load_up_x_1, b.slot(0x28u));
                                    b.write4(store_tmp_up_x, b.slot(0x60u), b.xmm_bits(0));
                                    (void)b.read4(load_up_z_1, b.slot(0x30u));
                                    b.write4(store_tmp_up_y, b.slot(0x68u), b.xmm_bits(5));
                                    (void)b.read4(mat_m10_up, b.slot(0x80u));
                                    (void)b.read4(mat_m20_up, b.slot(0x8cu));
                                    (void)b.read4(load_up_y_2, b.slot(0x2cu));
                                    (void)b.read4(mat_m21_up, b.slot(0x90u));
                                    b.write4(store_up_x_mat, b.slot(0x28u), b.xmm_bits(6));
                                    (void)b.read4(mat_m11_up, b.slot(0x84u));
                                    (void)b.read4(mat_m22_up, b.slot(0x94u));
                                    (void)b.read4(load_tmp_up_y, b.slot(0x68u));
                                    (void)b.read4(load_tmp_up_x, b.slot(0x60u));
                                    b.write4(store_up_z_mat, b.slot(0x30u), b.xmm_bits(0));
                                    (void)b.read4(load_one_3, one_constant);
                                    b.write4(store_up_y_mat, b.slot(0x2cu), b.xmm_bits(5));
                                }

                                // Dispatch by attachment tag group.
                                const std::uint32_t cur_group = b.read4(part_tag_group_2, kept.part_ptr + 0xcu);
                                if (b.cmp_equal(cur_group, tag_lens)) {
                                    if (!b.cmp_signed_lt(kept.lens_count, max_lens_count)) {
                                        b.hit_lens_cap_reached();
                                    } else {
                                        const std::uint32_t dur = b.read4(lens_duration, kept.effect + 0x64u);
                                        if (!b.ucomiss_nonzero(dur)) {
                                            b.hit_lens_dur_zero();
                                        } else {
                                            const std::uint32_t td = b.read4(lens_tag_datum, kept.part_ptr + 0x10u);
                                            const std::uint32_t age = b.read4(lens_age, kept.effect + 0x60u);
                                            const std::uint32_t tb = b.read4(tags_base_lens, tags_global);
                                            const std::uint32_t toff = b.tag_entry_offset_edx_and_div(td, age);
                                            const std::uint32_t tptr = b.read4(lens_tag_ptr, tb + toff + 8u);
                                            b.clamp_one_minus_t_lens();
                                            (void)b.read2(lens_func_id, tptr + 0x3cu);
                                            b.call_17f8a0(kept);
                                            const std::uint32_t one_l = b.read4(load_one_lens, one_constant);
                                            const std::uint32_t sc_l = b.read4(load_scale_lens, b.slot(0x10u));
                                            b.write4(store_scale_lens, b.slot(0x10u), b.finish_lens_scale(one_l, sc_l));
                                        }
                                        const std::uint32_t sc_sub = b.read4(load_scale_submit_lens, b.slot(0x10u));
                                        b.submit_lens_3e9b0_2db80(sc_sub, kept);
                                        const std::uint32_t lcnt = b.read4(load_lens_count_inc, b.slot(0x24u));
                                        kept.event_ptr = b.read4(reload_event_ptr, b.slot(0x6cu));
                                        const std::uint32_t next_lc = b.inc_eax(lcnt);
                                        b.write4(store_lens_count_inc, b.slot(0x24u), next_lc);
                                        kept.lens_count = b.set_esi(next_lc);
                                    }
                                } else if (b.cmp_equal(cur_group, tag_mgs2)) {
                                    const std::uint32_t dur = b.read4(mgs2_duration, kept.effect + 0x64u);
                                    if (!b.ucomiss_nonzero(dur)) {
                                        b.hit_mgs2_dur_zero();
                                    } else {
                                        const std::uint32_t td = b.read4(mgs2_tag_datum, kept.part_ptr + 0x10u);
                                        const std::uint32_t tb = b.read4(tags_base_mgs2, tags_global);
                                        const std::uint32_t toff = b.tag_entry_offset_edx(td);
                                        const std::uint32_t tptr = b.read4(mgs2_tag_ptr, tb + toff + 8u);
                                        const std::uint32_t bcnt = b.read4(mgs2_block_count, tptr + 8u);
                                        if (!b.test_signed_gt_zero(bcnt)) {
                                            b.hit_mgs2_blocks_empty();
                                        } else {
                                            const std::uint32_t bptr = b.read4(mgs2_block_ptr, tptr + 0xcu);
                                            const std::uint32_t bfl = b.read1(mgs2_block_flags, bptr);
                                            if (b.test_bit4_byte(bfl)) {
                                                b.hit_mgs2_block_flag10();
                                            } else {
                                                const std::uint32_t age = b.read4(mgs2_age, kept.effect + 0x60u);
                                                b.clamp_one_minus_t_mgs2(age);
                                                const std::uint32_t cr = b.read4(load_color_r_mgs2, b.slot(0x44u));
                                                b.write4(store_color_r_mgs2, b.slot(0x44u), b.mul_xmm2_xmm1(cr));
                                                const std::uint32_t cg = b.read4(load_color_g_mgs2, b.slot(0x48u));
                                                const std::uint32_t cb = b.read4(load_color_b_mgs2, b.slot(0x4cu));
                                                b.scale_color_gb_mgs2(cg, cb);
                                                b.write4(store_color_g_mgs2, b.slot(0x48u), b.xmm_bits(2));
                                                b.write4(store_color_b_mgs2, b.slot(0x4cu), b.xmm_bits(1));
                                            }
                                        }
                                    }
                                    const std::uint32_t sc_m = b.read4(load_scale_mgs2, b.slot(0x10u));
                                    const std::uint32_t td_m = b.read4(part_tag_datum_mgs2, kept.part_ptr + 0x10u);
                                    b.submit_mgs2_42840(sc_m, td_m, kept);
                                } else if (b.cmp_equal(cur_group, tag_tdtl)) {
                                    const std::uint32_t dur = b.read4(tdtl_duration, kept.effect + 0x64u);
                                    if (!b.tdtl_dur_gt_zero(dur)) {
                                        b.hit_tdtl_dur_nonpos();
                                    } else {
                                        const std::uint32_t age = b.read4(tdtl_age, kept.effect + 0x60u);
                                        const std::uint32_t dur2 = b.read4(tdtl_duration_2, kept.effect + 0x64u);
                                        b.clamp_one_minus_t_tdtl(age, dur2);
                                    }
                                    const std::uint32_t e48 = b.read4(effect_48_tdtl, kept.effect + 0x48u);
                                    const std::uint32_t td_t = b.read4(part_tag_datum_tdtl, kept.part_ptr + 0x10u);
                                    b.submit_tdtl_c6120(e48, td_t, kept);
                                }

                                const std::uint32_t mode_n = b.read4(load_loc_mode_next, b.slot(0x34u));
                                part_loc = b.call_17dce0_next(mode_n, kept);
                                if (!b.test_dword_nz(part_loc)) {
                                    b.hit_loc_next_done();
                                    break;
                                }
                                b.hit_loc_next_present();
                            }
                        }
                    }
                }
            }
        }

        const std::uint32_t pidx = b.read4(load_part_idx_step, b.slot(0x54u));
        const std::uint32_t poff = b.read4(load_part_off_step, b.slot(0x20u));
        const std::uint32_t pcnt = b.read4(event_part_count_step, kept.event_ptr + 0x18u);
        const std::uint32_t next_pidx = b.advance_part_loop(pidx, poff, pcnt);
        b.write4(store_part_idx_step, b.slot(0x54u), next_pidx);
        b.write4(store_part_off_step, b.slot(0x20u), b.gp_edx());
        if (!b.signed_lt_flag()) break;
    }

    b.epilogue(true);
}

} // namespace halo2::native_effect_attachment_submit
