#pragma once
// Native TU1.5 character surface-slide solver (1FA510).
// Adjusts character velocity for supporting platform / relative velocity,
// checks preferred walkable surface, iteratively selects up to 3 blocking
// Havok contact planes (projecting along 1 plane or the 2-plane cross line),
// commits the blended surface normal via 1FAD40, computes contact push-depth
// and dynamic object index, and returns whether a walkable surface was found.
#include <cstdint>

namespace halo2::native_character_surface_slide {

inline constexpr std::uint32_t havok_components_global = 0x52be5cu;
inline constexpr std::uint32_t object_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t default_up_global = 0x474d10u;
inline constexpr std::uint32_t default_down_global = 0x474d1cu;
inline constexpr std::uint32_t neg_one_constant = 0x46a0dcu;
inline constexpr std::uint32_t damp_constant = 0x46a20cu;
inline constexpr std::uint32_t epsilon_constant = 0x46a0ecu;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t best_dot_init_constant = 0x45695cu;
inline constexpr std::uint32_t dot_thresh_constant = 0x46a71cu;
inline constexpr std::uint32_t depth_offset_constant = 0x46a180u;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;
inline constexpr std::uint32_t contact_stride = 0x48u;

enum class Access {
    arg_phys_ctx,
    ctx_havok_handle,
    havok_table,
    havok_data,
    in_dir_y,
    in_dir_x,
    in_dir_z,
    store_base_vel_x,
    arg_out_push_1,
    init_out_push,
    store_base_vel_y,
    load_def_up_ptr,
    def_up_x,
    store_base_vel_z,
    arg_out_normal_1,
    init_out_normal_x,
    def_up_y,
    init_out_normal_y,
    def_up_z,
    arg_out_obj_1,
    init_out_normal_z,
    arg_out_plane_1,
    arg_use_vel_ctx,
    init_out_plane,
    save_havok_entry,
    init_plane_count,
    init_out_obj,
    ctx_support_obj_1,
    sub_plat_base_x,
    sub_plat_vel_x,
    store_plat_base_x,
    sub_plat_base_y,
    sub_plat_vel_y,
    store_plat_base_y,
    sub_plat_base_z,
    sub_plat_vel_z,
    sub_ctx_base_x,
    sub_ctx_vel_x,
    store_ctx_base_x,
    sub_ctx_base_y,
    sub_ctx_vel_y,
    store_ctx_base_y,
    sub_ctx_base_z,
    sub_ctx_vel_z,
    store_adj_base_z,
    copy_base_x,
    copy_base_y,
    copy_base_z,
    store_work_x_1,
    ctx_pref_surface_1,
    store_work_y_1,
    store_work_z_1,
    pref_contact_count,
    init_pref_idx,
    save_pref_count,
    pref_contacts_ptr,
    ctx_pref_surface_2,
    pref_contact_surf,
    pref_char_def,
    pref_contact_nz,
    pref_def_min_nz,
    pref_def_0c,
    pref_phys_flags,
    pref_arg_use_vel,
    reload_havok_pref,
    reload_pref_count,
    load_pref_idx,
    store_pref_idx,
    pref_neg_scale,
    pref_n_x,
    pref_n_y,
    pref_n_z,
    store_work_x_pref,
    store_work_y_pref,
    store_work_z_pref,
    load_work_z_1,
    load_work_y_1,
    load_work_x_1,
    cond_char_def,
    cond_def_flags,
    cond_phys_flags_b,
    cond_phys_flags_w,
    load_474d1c_ptr,
    ctx_prev_support,
    ctx_support_obj_2,
    vec_474d1c_x_1,
    store_work_x_474d1c_1,
    vec_474d1c_y_1,
    vec_474d1c_z_1,
    reload_work_x_474d1c_1,
    store_work_y_474d1c_1,
    reload_work_y_474d1c_1,
    store_work_z_474d1c_1,
    reload_work_z_474d1c_1,
    load_damp_const,
    store_work_z_damp,
    vel_ctx_sub_x,
    vel_ctx_sub_y,
    vel_ctx_sub_z,
    store_work_x_sub,
    store_work_y_sub,
    store_work_z_sub,
    ctx_override_x,
    ctx_override_y,
    ctx_override_z,
    vec_474d1c_x_2,
    vec_474d1c_y_2,
    store_work_x_474d1c_2,
    vec_474d1c_z_2,
    reload_work_x_474d1c_2,
    store_work_y_474d1c_2,
    reload_work_y_474d1c_2,
    store_work_z_474d1c_2,
    reload_work_z_474d1c_2,
    norm_y_1,
    norm_y_2,
    norm_x_1,
    norm_x_2,
    norm_z_1,
    norm_z_2,
    store_vel_len,
    load_eps_1,
    reload_vel_len,
    load_one_1,
    store_norm_x,
    store_norm_y,
    store_norm_z,
    copy_norm_x,
    copy_norm_y,
    copy_norm_z,
    store_slide_x_init,
    load_slide_x_init,
    store_slide_y_init,
    load_slide_y_init,
    store_slide_z_init,
    init_slide_iter,
    slide_contact_count,
    load_best_dot_init,
    init_best_dot,
    init_best_idx,
    init_scan_idx,
    save_slide_count,
    slide_contacts_ptr,
    slide_phys_flags,
    save_phys_flags_raw,
    save_phys_flags_shr1,
    save_scan_contact,
    save_scan_nz_ptr,
    reload_phys_flags_shr1,
    slide_char_def,
    slide_def_0c,
    slide_arg_use_vel,
    reload_scan_contact,
    check_phys_flags_raw,
    slide_pref_surf,
    reload_nz_ptr_match,
    slide_contact_surf,
    reload_nz_ptr_dot,
    slide_n_y,
    slide_n_x,
    reload_slide_z,
    slide_n_z,
    load_dot_thresh,
    reload_best_dot,
    load_scan_idx_win,
    store_best_dot,
    store_best_idx,
    reload_nz_ptr_skip,
    load_scan_idx_step,
    load_scan_contact_step,
    store_scan_nz_ptr,
    reload_slide_count_step,
    store_scan_idx,
    store_scan_contact,
    load_best_idx_after,
    reload_havok_slide,
    reload_slide_count_none,
    load_plane_count_none,
    fb_char_def,
    fb_def_flags,
    fb_contacts_ptr,
    fb_neg_scale,
    fb_n_x,
    fb_n_y,
    fb_n_z,
    store_work_x_fb,
    reload_work_x_fb,
    store_work_y_fb,
    reload_work_y_fb,
    store_work_z_fb,
    reload_work_z_fb,
    store_best_idx_fb,
    store_slide_y_fb,
    load_slide_y_fb,
    reload_best_idx_fb,
    store_slide_x_fb,
    load_slide_x_fb,
    store_slide_z_fb,
    load_work_y_proj,
    load_best_dot_proj,
    load_work_x_proj,
    arg_out_plane_2,
    store_out_plane,
    load_plane_count_commit,
    store_chosen_plane,
    store_plane_count,
    load_chosen_1,
    p2_contacts_ptr,
    load_chosen_0,
    p2_n0_y,
    p2_n1_z_1,
    p2_n0_z_1,
    p2_n1_y_1,
    store_cross_x,
    p2_n1_x_1,
    p2_n0_z_2,
    p2_n0_x_1,
    p2_n1_z_2,
    store_cross_y,
    load_cross_y_xmm,
    p2_n0_x_2,
    p2_n1_y_2,
    p2_n1_x_2,
    p2_n0_y_2,
    store_cross_z,
    load_cross_z_xmm,
    cross_len_z,
    cross_len_y_1,
    cross_len_y_2,
    cross_len_x_1,
    cross_len_x_2,
    store_cross_len,
    load_eps_2,
    load_one_2,
    reload_cross_len,
    reload_cross_x_norm,
    reload_cross_x_raw,
    p2_work_z,
    store_slide_z_p2,
    p1_n_x,
    p1_n_z,
    p1_n_y,
    p1_work_z,
    store_slide_z_p1,
    load_slide_iter,
    store_slide_iter,
    arg_out_normal_2,
    load_plane_count_call,
    arg_use_vel_u32,
    final_phys_flags_1,
    final_contact_count_1,
    final_char_def_1,
    final_ctx_24,
    final_def_0c_f,
    store_has_bit1,
    init_final_idx,
    init_final_off,
    reload_havok_final,
    final_contacts_ptr,
    load_final_off_1,
    final_char_def_2,
    final_def_0c_2,
    final_phys_flags_2,
    final_arg_use_vel,
    final_n_z,
    final_base_z,
    final_n_y,
    final_base_y,
    load_has_bit1,
    final_base_x,
    final_n_x,
    load_depth_offset,
    final_contact_depth,
    arg_out_push_2,
    load_out_push_cur,
    store_out_push,
    final_contact_obj,
    arg_out_obj_2,
    load_out_obj_cur,
    obj_table_ptr,
    obj_table_data,
    obj_type_byte,
    store_out_obj,
    load_final_off_2,
    load_final_idx_2,
    store_final_off,
    reload_havok_final_step,
    final_contact_count_2,
    store_final_idx,
    load_plane_count_ret,
    arg_out_normal_3,
    ret_char_def,
    ret_out_normal_z,
    ret_def_min_nz,
    count,
};

struct Kept {
    std::uint32_t havok_entry = 0;
    std::uint32_t phys_ctx = 0;
    std::uint32_t vel_ctx = 0;
    std::uint32_t contact_ptr = 0;
};

template<class Boundary>
void solve_character_surface_slide(Boundary &b) {
    using enum Access;
    Kept kept{};
    std::uint32_t in_dir = 0;
    b.prologue(kept, in_dir);

    const std::uint32_t havok_handle = b.read4(ctx_havok_handle, kept.phys_ctx + 0x40u);
    const std::uint32_t havok_idx = b.mask_havok_idx(havok_handle);
    const std::uint32_t havok_tbl = b.read4(havok_table, havok_components_global);
    const std::uint32_t havok_base = b.read4(havok_data, havok_tbl + 0x44u);
    const std::uint32_t dir_y = b.read4(in_dir_y, in_dir + 4u);
    kept.havok_entry = b.compute_havok_entry(havok_idx, havok_base);
    const std::uint32_t dir_x = b.read4(in_dir_x, in_dir);
    const std::uint32_t dir_z = b.read4(in_dir_z, in_dir + 8u);
    b.write4(store_base_vel_x, b.slot(0x40u), dir_x);
    const std::uint32_t out_push = b.read4(arg_out_push_1, b.slot(0x84u));
    b.write4(init_out_push, out_push, b.xmm_bits(6));
    b.write4(store_base_vel_y, b.slot(0x44u), dir_y);
    const std::uint32_t def_up_ptr = b.read4(load_def_up_ptr, default_up_global);
    const std::uint32_t up_x = b.read4(def_up_x, def_up_ptr);
    b.write4(store_base_vel_z, b.slot(0x48u), dir_z);
    const std::uint32_t out_normal = b.read4(arg_out_normal_1, b.slot(0x7cu));
    b.write4(init_out_normal_x, out_normal, up_x);
    const std::uint32_t up_y = b.read4(def_up_y, def_up_ptr + 4u);
    b.write4(init_out_normal_y, out_normal + 4u, up_y);
    const std::uint32_t up_z = b.read4(def_up_z, def_up_ptr + 8u);
    const std::uint32_t out_obj = b.read4(arg_out_obj_1, b.slot(0x88u));
    b.write4(init_out_normal_z, out_normal + 8u, up_z);
    const std::uint32_t out_plane = b.read4(arg_out_plane_1, b.slot(0x80u));
    const std::uint32_t use_vel = b.read1(arg_use_vel_ctx, b.slot(0x78u));
    const bool use_vel_flag = b.test_byte_nz(use_vel);
    b.write4(init_out_plane, out_plane, none);
    b.push_edi();
    b.write4(save_havok_entry, b.slot(0x78u), kept.havok_entry);
    b.write4(init_plane_count, b.slot(0x10u), 0u);
    b.write4(init_out_obj, out_obj, none);

    // Phase 1: subtract relative velocity (vel_ctx or supporting object).
    if (use_vel_flag) {
        b.hit_use_vel_ctx();
        const std::uint32_t ax = b.read4(sub_ctx_base_x, b.slot(0x44u));
        const std::uint32_t bx0 = b.read4(sub_ctx_vel_x, kept.vel_ctx);
        b.write4(store_ctx_base_x, b.slot(0x44u), b.sub_f32_xmm0(ax, bx0));
        const std::uint32_t ay = b.read4(sub_ctx_base_y, b.slot(0x48u));
        const std::uint32_t by0 = b.read4(sub_ctx_vel_y, kept.vel_ctx + 4u);
        b.write4(store_ctx_base_y, b.slot(0x48u), b.sub_f32_xmm0(ay, by0));
        const std::uint32_t az = b.read4(sub_ctx_base_z, b.slot(0x4cu));
        const std::uint32_t bz0 = b.read4(sub_ctx_vel_z, kept.vel_ctx + 8u);
        b.write4(store_adj_base_z, b.slot(0x4cu), b.sub_f32_xmm0(az, bz0));
    } else {
        const std::uint32_t support = b.read4(ctx_support_obj_1, kept.phys_ctx + 4u);
        if (b.is_none(support)) {
            b.hit_no_support_obj();
        } else if (b.call_10f080(support, kept)) {
            b.hit_support_vel_true();
            const std::uint32_t ax = b.read4(sub_plat_base_x, b.slot(0x44u));
            const std::uint32_t bx0 = b.read4(sub_plat_vel_x, b.slot(0x5cu));
            b.write4(store_plat_base_x, b.slot(0x44u), b.sub_f32_xmm0(ax, bx0));
            const std::uint32_t ay = b.read4(sub_plat_base_y, b.slot(0x48u));
            const std::uint32_t by0 = b.read4(sub_plat_vel_y, b.slot(0x60u));
            b.write4(store_plat_base_y, b.slot(0x48u), b.sub_f32_xmm0(ay, by0));
            const std::uint32_t az = b.read4(sub_plat_base_z, b.slot(0x4cu));
            const std::uint32_t bz0 = b.read4(sub_plat_vel_z, b.slot(0x64u));
            b.write4(store_adj_base_z, b.slot(0x4cu), b.sub_f32_xmm0(az, bz0));
        } else {
            b.hit_support_vel_false();
        }
    }

    // Phase 2: copy base_vel -> work_vel, check preferred walkable contact.
    const std::uint32_t bx = b.read4(copy_base_x, b.slot(0x44u));
    const std::uint32_t by = b.read4(copy_base_y, b.slot(0x48u));
    const std::uint32_t bz = b.read4(copy_base_z, b.slot(0x4cu));
    b.write4(store_work_x_1, b.slot(0x38u), bx);
    const std::uint32_t pref_surf = b.read4(ctx_pref_surface_1, kept.phys_ctx + 0x44u);
    const bool pref_none = b.is_none(pref_surf);
    b.write4(store_work_y_1, b.slot(0x3cu), by);
    b.write4(store_work_z_1, b.slot(0x40u), bz);

    bool pref_accepted = false;
    if (pref_none) {
        b.hit_no_preferred_surface();
    } else {
        std::uint32_t count = b.read4(pref_contact_count, kept.havok_entry + 0x8cu);
        const bool has_contacts = b.test_signed_gt_zero(count);
        b.write4(init_pref_idx, b.slot(0x24u), 0u);
        b.write4(save_pref_count, b.slot(0x2cu), count);
        if (!has_contacts) {
            b.hit_pref_no_contacts();
        } else {
            kept.contact_ptr = b.read4(pref_contacts_ptr, kept.havok_entry + 0x88u);
            for (;;) {
                const std::uint32_t want_surf = b.read4(ctx_pref_surface_2, kept.phys_ctx + 0x44u);
                const std::uint32_t got_surf = b.read4(pref_contact_surf, kept.contact_ptr + 0x14u);
                if (!b.cmp_equal(want_surf, got_surf)) {
                    b.hit_pref_handle_miss();
                } else {
                    const std::uint32_t char_def = b.read4(pref_char_def, kept.phys_ctx);
                    const std::uint32_t nz = b.read4(pref_contact_nz, kept.contact_ptr + 0x30u);
                    const std::uint32_t min_nz = b.read4(pref_def_min_nz, char_def + 0x54u);
                    if (!b.comiss_gt(nz, min_nz)) {
                        b.hit_pref_not_walkable();
                    } else {
                        const std::uint32_t def_0c = b.read4(pref_def_0c, char_def + 0xcu);
                        const std::uint32_t pflags = b.read4(pref_phys_flags, kept.phys_ctx + 0x18u);
                        const bool ok = b.call_1fb120_pref(def_0c, pflags, kept);
                        kept.havok_entry = b.read4(reload_havok_pref, b.slot(0x78u));
                        if (ok) {
                            b.hit_pref_match_accept();
                            const std::uint32_t scale = b.read4(pref_neg_scale, neg_one_constant);
                            const std::uint32_t nx = b.read4(pref_n_x, kept.contact_ptr + 0x28u);
                            const std::uint32_t ny = b.read4(pref_n_y, kept.contact_ptr + 0x2cu);
                            const std::uint32_t nz2 = b.read4(pref_n_z, kept.contact_ptr + 0x30u);
                            b.scale_pref_normal(scale, nx, ny, nz2);
                            b.write4(store_work_x_pref, b.slot(0x38u), b.xmm_bits(3));
                            b.write4(store_work_y_pref, b.slot(0x3cu), b.xmm_bits(1));
                            b.write4(store_work_z_pref, b.slot(0x40u), b.xmm_bits(2));
                            pref_accepted = true;
                            break;
                        }
                        b.hit_pref_1fb120_false();
                        count = b.read4(reload_pref_count, b.slot(0x2cu));
                    }
                }
                const std::uint32_t idx = b.read4(load_pref_idx, b.slot(0x24u));
                const std::uint32_t next_idx = b.advance_pref_loop(idx, kept.contact_ptr, count);
                b.write4(store_pref_idx, b.slot(0x24u), next_idx);
                if (!b.signed_lt_flag()) break;
            }
        }
    }
    if (!pref_accepted) {
        (void)b.read4(load_work_z_1, b.slot(0x40u));
        (void)b.read4(load_work_y_1, b.slot(0x3cu));
        (void)b.read4(load_work_x_1, b.slot(0x38u));
    }

    // Phase 3: condition work_vel based on definition and physics flags.
    const std::uint32_t cond_def = b.read4(cond_char_def, kept.phys_ctx);
    const std::uint32_t def_flags = b.read4(cond_def_flags, cond_def);
    bool do_vel_ctx_sub = false;
    bool skip_to_norm = false;
    if (b.test_bit3(def_flags)) {
        const std::uint32_t pflags_b = b.read1(cond_phys_flags_b, kept.phys_ctx + 0x18u);
        if (b.test_bit1_byte(pflags_b)) {
            b.hit_def_bit3_phys_bit1();
            do_vel_ctx_sub = true;
        } else {
            b.hit_def_bit3_no_phys_bit1();
            skip_to_norm = true;
        }
    } else {
        const std::uint32_t pflags_w = b.read4(cond_phys_flags_w, kept.phys_ctx + 0x18u);
        const std::uint32_t masked_bit1 = b.mask_bit1_dword(pflags_w);
        const std::uint32_t down_ptr = b.read4(load_474d1c_ptr, default_down_global);
        if (masked_bit1 != 0u) {
            b.hit_phys_bit1_set();
        } else {
            const std::uint32_t prev_sup = b.read4(ctx_prev_support, kept.phys_ctx + 8u);
            const std::uint32_t cur_sup = b.read4(ctx_support_obj_2, kept.phys_ctx + 4u);
            if (b.cmp_equal(prev_sup, cur_sup)) {
                b.hit_same_support_copy();
                b.set_edx_copy(down_ptr);
                const std::uint32_t dx = b.read4(vec_474d1c_x_1, down_ptr);
                b.write4(store_work_x_474d1c_1, b.slot(0x38u), dx);
                const std::uint32_t dy = b.read4(vec_474d1c_y_1, down_ptr + 4u);
                const std::uint32_t dz = b.read4(vec_474d1c_z_1, down_ptr + 8u);
                (void)b.read4(reload_work_x_474d1c_1, b.slot(0x38u));
                b.write4(store_work_y_474d1c_1, b.slot(0x3cu), dy);
                (void)b.read4(reload_work_y_474d1c_1, b.slot(0x3cu));
                b.write4(store_work_z_474d1c_1, b.slot(0x40u), dz);
                (void)b.read4(reload_work_z_474d1c_1, b.slot(0x40u));
            } else {
                if (b.comiss_xmm6_gt_xmm2()) {
                    b.hit_vz_neg_damp();
                    const std::uint32_t damp = b.read4(load_damp_const, damp_constant);
                    b.mul_xmm2(damp);
                    b.write4(store_work_z_damp, b.slot(0x40u), b.xmm_bits(2));
                } else {
                    b.hit_vz_nonneg();
                }
            }
        }
        if (b.test_dword_nz(masked_bit1)) {
            do_vel_ctx_sub = true;
        } else {
            const std::uint32_t ox = b.read4(ctx_override_x, kept.phys_ctx + 0x34u);
            const std::uint32_t oy = b.read4(ctx_override_y, kept.phys_ctx + 0x38u);
            const std::uint32_t oz = b.read4(ctx_override_z, kept.phys_ctx + 0x3cu);
            if (b.override_len2_is_zero(ox, oy, oz)) {
                b.hit_override_vel_zero();
                const std::uint32_t dx = b.read4(vec_474d1c_x_2, down_ptr);
                const std::uint32_t dy = b.read4(vec_474d1c_y_2, down_ptr + 4u);
                b.write4(store_work_x_474d1c_2, b.slot(0x38u), dx);
                const std::uint32_t dz = b.read4(vec_474d1c_z_2, down_ptr + 8u);
                (void)b.read4(reload_work_x_474d1c_2, b.slot(0x38u));
                b.write4(store_work_y_474d1c_2, b.slot(0x3cu), dy);
                (void)b.read4(reload_work_y_474d1c_2, b.slot(0x3cu));
                b.write4(store_work_z_474d1c_2, b.slot(0x40u), dz);
                (void)b.read4(reload_work_z_474d1c_2, b.slot(0x40u));
            } else {
                b.hit_override_vel_nonzero();
            }
        }
    }
    if (!skip_to_norm && do_vel_ctx_sub) {
        const std::uint32_t sx = b.read4(vel_ctx_sub_x, kept.vel_ctx + 0x64u);
        const std::uint32_t sy = b.read4(vel_ctx_sub_y, kept.vel_ctx + 0x68u);
        const std::uint32_t sz = b.read4(vel_ctx_sub_z, kept.vel_ctx + 0x6cu);
        b.sub_work_by_vel_ctx(sx, sy, sz);
        b.write4(store_work_x_sub, b.slot(0x38u), b.xmm_bits(3));
        b.write4(store_work_y_sub, b.slot(0x3cu), b.xmm_bits(1));
        b.write4(store_work_z_sub, b.slot(0x40u), b.xmm_bits(2));
    }

    // Normalize work_vel via x87 length.
    const std::uint32_t wy1 = b.read4(norm_y_1, b.slot(0x3cu));
    const std::uint32_t wy2 = b.read4(norm_y_2, b.slot(0x3cu));
    const std::uint32_t wx1 = b.read4(norm_x_1, b.slot(0x38u));
    const std::uint32_t wx2 = b.read4(norm_x_2, b.slot(0x38u));
    const std::uint32_t wz1 = b.read4(norm_z_1, b.slot(0x40u));
    const std::uint32_t wz2 = b.read4(norm_z_2, b.slot(0x40u));
    const std::uint32_t vel_len = b.x87_vec_len(wy1, wy2, wx1, wx2, wz1, wz2);
    b.write4(store_vel_len, b.slot(0x24u), vel_len);
    b.x87_fabs_st0();
    const std::uint32_t eps1 = b.read4(load_eps_1, epsilon_constant);
    const bool vel_small = b.x87_eps_gt_abs_st0(eps1);

    if (vel_small) {
        b.hit_vel_too_small();
    } else {
        const std::uint32_t len_f = b.read4(reload_vel_len, b.slot(0x24u));
        const std::uint32_t one_f = b.read4(load_one_1, one_constant);
        const bool len_is_nonzero = b.normalize_work_vel(len_f, one_f);
        b.write4(store_norm_x, b.slot(0x38u), b.xmm_bits(4));
        b.write4(store_norm_y, b.slot(0x3cu), b.xmm_bits(1));
        b.write4(store_norm_z, b.slot(0x40u), b.xmm_bits(0));
        if (!len_is_nonzero) {
            b.hit_vel_len_zero();
        } else {
            b.hit_enter_slide_loop();
            const std::uint32_t nx = b.read4(copy_norm_x, b.slot(0x38u));
            const std::uint32_t ny = b.read4(copy_norm_y, b.slot(0x3cu));
            const std::uint32_t nz = b.read4(copy_norm_z, b.slot(0x40u));
            b.write4(store_slide_x_init, b.slot(0x5cu), nx);
            (void)b.read4(load_slide_x_init, b.slot(0x5cu));
            b.write4(store_slide_y_init, b.slot(0x60u), ny);
            (void)b.read4(load_slide_y_init, b.slot(0x60u));
            b.write4(store_slide_z_init, b.slot(0x64u), nz);
            b.write4(init_slide_iter, b.slot(0x2cu), 0u);

            // Phase 4: Up-to-3-plane iterative contact slide loop.
            for (;;) {
                std::uint32_t cnt = b.read4(slide_contact_count, kept.havok_entry + 0x8cu);
                const bool has_cnt = b.test_signed_gt_zero(cnt);
                const std::uint32_t init_dot = b.read4(load_best_dot_init, best_dot_init_constant);
                b.write4(init_best_dot, b.slot(0x24u), init_dot);
                b.write4(init_best_idx, b.slot(0x18u), none);
                b.write4(init_scan_idx, b.slot(0x1cu), 0u);
                b.write4(save_slide_count, b.slot(0x28u), cnt);

                bool found_plane = false;
                std::uint32_t best_idx = none;
                if (!has_cnt) {
                    b.hit_slide_no_contacts();
                } else {
                    kept.contact_ptr = b.read4(slide_contacts_ptr, kept.havok_entry + 0x88u);
                    const std::uint32_t pf_raw = b.read4(slide_phys_flags, kept.phys_ctx + 0x18u);
                    b.write4(save_phys_flags_raw, b.slot(0x34u), pf_raw);
                    const std::uint32_t pf_shr1 = b.shr1_ebx(pf_raw);
                    const std::uint32_t nz_ptr0 = kept.contact_ptr + 0x30u;
                    b.set_ecx_nz_ptr(nz_ptr0);
                    b.write4(save_phys_flags_shr1, b.slot(0x30u), pf_shr1);
                    b.write4(save_scan_contact, b.slot(0x20u), kept.contact_ptr);
                    b.write4(save_scan_nz_ptr, b.slot(0x14u), nz_ptr0);

                    bool first_inner = true;
                    for (;;) {
                        const std::uint32_t cur_pf_shr1 =
                            first_inner ? pf_shr1 : b.read4(reload_phys_flags_shr1, b.slot(0x30u));
                        first_inner = false;
                        const std::uint32_t sdef = b.read4(slide_char_def, kept.phys_ctx);
                        const std::uint32_t sdef_0c = b.read4(slide_def_0c, sdef + 0xcu);
                        const bool ok = b.call_1fb120_slide(sdef_0c, cur_pf_shr1, kept);
                        std::uint32_t nz_ptr = 0;
                        if (!ok) {
                            b.hit_slide_1fb120_false();
                            nz_ptr = b.read4(reload_nz_ptr_skip, b.slot(0x14u));
                        } else {
                            bool compute_dot = true;
                            const std::uint32_t pf_b = b.read1(check_phys_flags_raw, b.slot(0x34u));
                            if (b.test_bit1_byte(pf_b)) {
                                const std::uint32_t pref = b.read4(slide_pref_surf, kept.phys_ctx + 0x44u);
                                if (b.is_none(pref)) {
                                    b.hit_slide_no_pref_surface();
                                    nz_ptr = b.read4(reload_nz_ptr_dot, b.slot(0x14u));
                                } else {
                                    nz_ptr = b.read4(reload_nz_ptr_match, b.slot(0x14u));
                                    const std::uint32_t surf = b.read4(slide_contact_surf, nz_ptr - 0x1cu);
                                    if (!b.cmp_equal(pref, surf)) {
                                        b.hit_slide_surface_mismatch();
                                        compute_dot = false;
                                    } else {
                                        b.hit_slide_surface_match();
                                    }
                                }
                            } else {
                                b.hit_slide_no_phys_bit1();
                                nz_ptr = b.read4(reload_nz_ptr_dot, b.slot(0x14u));
                            }
                            if (compute_dot) {
                                const std::uint32_t cny = b.read4(slide_n_y, nz_ptr - 4u);
                                const std::uint32_t cnx = b.read4(slide_n_x, nz_ptr - 8u);
                                const std::uint32_t sz = b.read4(reload_slide_z, b.slot(0x64u));
                                const std::uint32_t cnz = b.read4(slide_n_z, nz_ptr);
                                const std::uint32_t dot = b.slide_plane_dot(cnx, cny, cnz, sz);
                                const std::uint32_t thresh = b.read4(load_dot_thresh, dot_thresh_constant);
                                if (!b.comiss_gt_xmm1_xmm0(thresh, dot)) {
                                    b.hit_slide_dot_above_thresh();
                                } else {
                                    const std::uint32_t best_d = b.read4(reload_best_dot, b.slot(0x24u));
                                    if (!b.comiss_gt_xmm1_xmm0(best_d, dot)) {
                                        b.hit_slide_dot_not_better();
                                    } else {
                                        b.hit_slide_dot_better();
                                        const std::uint32_t j = b.read4(load_scan_idx_win, b.slot(0x1cu));
                                        b.write4(store_best_dot, b.slot(0x24u), dot);
                                        b.write4(store_best_idx, b.slot(0x18u), j);
                                    }
                                }
                            }
                        }
                        const std::uint32_t j = b.read4(load_scan_idx_step, b.slot(0x1cu));
                        const std::uint32_t cptr = b.read4(load_scan_contact_step, b.slot(0x20u));
                        const std::uint32_t next_nz = b.add_eax_stride(nz_ptr);
                        const std::uint32_t next_j = b.inc_ecx(j);
                        b.write4(store_scan_nz_ptr, b.slot(0x14u), next_nz);
                        const std::uint32_t lim = b.read4(reload_slide_count_step, b.slot(0x28u));
                        const std::uint32_t next_cptr = b.add_ebx_stride(cptr);
                        const bool more = b.cmp_signed_lt(next_j, lim);
                        b.write4(store_scan_idx, b.slot(0x1cu), next_j);
                        b.write4(store_scan_contact, b.slot(0x20u), next_cptr);
                        if (!more) break;
                    }
                    best_idx = b.read4(load_best_idx_after, b.slot(0x18u));
                    const bool is_neg1 = b.is_none(best_idx);
                    kept.havok_entry = b.read4(reload_havok_slide, b.slot(0x78u));
                    if (!is_neg1) {
                        b.hit_slide_found_plane();
                        found_plane = true;
                    } else {
                        cnt = b.read4(reload_slide_count_none, b.slot(0x28u));
                    }
                }

                if (found_plane) {
                    (void)b.read4(load_work_y_proj, b.slot(0x3cu));
                    (void)b.read4(load_best_dot_proj, b.slot(0x24u));
                    (void)b.read4(load_work_x_proj, b.slot(0x38u));
                } else {
                    const std::uint32_t pcnt = b.read4(load_plane_count_none, b.slot(0x10u));
                    if (b.test_dword_nz(pcnt)) {
                        b.hit_stop_with_planes();
                        break;
                    }
                    const std::uint32_t fb_def = b.read4(fb_char_def, kept.phys_ctx);
                    const std::uint32_t fb_fl = b.read4(fb_def_flags, fb_def);
                    if (!b.test_bit3_ecx(fb_fl)) {
                        b.hit_stop_no_def_bit3();
                        break;
                    }
                    if (!b.test_dword_nz(cnt)) {
                        b.hit_stop_zero_contacts();
                        break;
                    }
                    b.hit_fallback_plane0();
                    kept.contact_ptr = b.read4(fb_contacts_ptr, kept.havok_entry + 0x88u);
                    const std::uint32_t sc = b.read4(fb_neg_scale, neg_one_constant);
                    const std::uint32_t nx = b.read4(fb_n_x, kept.contact_ptr + 0x28u);
                    const std::uint32_t ny = b.read4(fb_n_y, kept.contact_ptr + 0x2cu);
                    const std::uint32_t nz = b.read4(fb_n_z, kept.contact_ptr + 0x30u);
                    b.scale_fb_normal(sc, nx, ny, nz);
                    b.write4(store_work_x_fb, b.slot(0x38u), b.xmm_bits(4));
                    const std::uint32_t rwx = b.read4(reload_work_x_fb, b.slot(0x38u));
                    b.write4(store_work_y_fb, b.slot(0x3cu), b.xmm_bits(5));
                    const std::uint32_t rwy = b.read4(reload_work_y_fb, b.slot(0x3cu));
                    b.finish_fb_z();
                    b.write4(store_work_z_fb, b.slot(0x40u), b.xmm_bits(0));
                    const std::uint32_t rwz = b.read4(reload_work_z_fb, b.slot(0x40u));
                    b.write4(store_best_idx_fb, b.slot(0x18u), 0u);
                    b.write4(store_slide_y_fb, b.slot(0x60u), rwy);
                    (void)b.read4(load_slide_y_fb, b.slot(0x60u));
                    best_idx = b.read4(reload_best_idx_fb, b.slot(0x18u));
                    b.write4(store_slide_x_fb, b.slot(0x5cu), rwx);
                    (void)b.read4(load_slide_x_fb, b.slot(0x5cu));
                    b.write4(store_slide_z_fb, b.slot(0x64u), rwz);
                }

                // Commit chosen plane and project slide_dir.
                const std::uint32_t out_pl = b.read4(arg_out_plane_2, b.slot(0x84u));
                b.write4(store_out_plane, out_pl, best_idx);
                const std::uint32_t pcnt = b.read4(load_plane_count_commit, b.slot(0x10u));
                b.write4(store_chosen_plane, b.slot(0x68u) + pcnt * 4u, best_idx);
                const std::uint32_t new_pcnt = b.commit_plane_step(pcnt, best_idx, kept.contact_ptr);
                b.write4(store_plane_count, b.slot(0x10u), new_pcnt);
                if (b.zf_flag()) {
                    b.hit_project_1_plane();
                    const std::uint32_t nx = b.read4(p1_n_x, kept.contact_ptr + 0x28u);
                    const std::uint32_t nz = b.read4(p1_n_z, kept.contact_ptr + 0x30u);
                    const std::uint32_t ny = b.read4(p1_n_y, kept.contact_ptr + 0x2cu);
                    b.project_1_plane_xy(nx, ny, nz);
                    const std::uint32_t wz = b.read4(p1_work_z, b.slot(0x40u));
                    b.project_1_plane_z(wz);
                    b.write4(store_slide_z_p1, b.slot(0x64u), b.xmm_bits(0));
                } else if (b.dec_eax_is_zero()) {
                    b.hit_project_2_planes();
                    const std::uint32_t idx1 = b.read4(load_chosen_1, b.slot(0x6cu));
                    const std::uint32_t base = b.read4(p2_contacts_ptr, kept.havok_entry + 0x88u);
                    const std::uint32_t n1_ptr = b.compute_plane_normal_ptr_eax(base, idx1);
                    const std::uint32_t idx0 = b.read4(load_chosen_0, b.slot(0x68u));
                    const std::uint32_t off0 = b.compute_plane_off_edx(idx0);
                    const std::uint32_t n0_y = b.read4(p2_n0_y, base + off0 * 8u + 0x2cu);
                    const std::uint32_t n0_ptr = b.compute_plane_normal_ptr_ecx(base, off0);
                    const std::uint32_t n1_z1 = b.read4(p2_n1_z_1, n1_ptr + 8u);
                    const std::uint32_t n0_z1 = b.read4(p2_n0_z_1, n0_ptr + 8u);
                    const std::uint32_t n1_y1 = b.read4(p2_n1_y_1, n1_ptr + 4u);
                    const std::uint32_t cx = b.x87_cross_comp(n0_y, n1_z1, n0_z1, n1_y1);
                    b.write4(store_cross_x, b.slot(0x50u), cx);
                    const std::uint32_t n1_x1 = b.read4(p2_n1_x_1, n1_ptr);
                    const std::uint32_t n0_z2 = b.read4(p2_n0_z_2, n0_ptr + 8u);
                    const std::uint32_t n0_x1 = b.read4(p2_n0_x_1, n0_ptr);
                    const std::uint32_t n1_z2 = b.read4(p2_n1_z_2, n1_ptr + 8u);
                    const std::uint32_t cy = b.x87_cross_comp(n1_x1, n0_z2, n0_x1, n1_z2);
                    b.write4(store_cross_y, b.slot(0x54u), cy);
                    (void)b.read4(load_cross_y_xmm, b.slot(0x54u));
                    const std::uint32_t n0_x2 = b.read4(p2_n0_x_2, n0_ptr);
                    const std::uint32_t n1_y2 = b.read4(p2_n1_y_2, n1_ptr + 4u);
                    const std::uint32_t n1_x2 = b.read4(p2_n1_x_2, n1_ptr);
                    const std::uint32_t n0_y2 = b.read4(p2_n0_y_2, n0_ptr + 4u);
                    const std::uint32_t cz = b.x87_cross_z_keep(n0_x2, n1_y2, n1_x2, n0_y2);
                    b.write4(store_cross_z, b.slot(0x58u), cz);
                    (void)b.read4(load_cross_z_xmm, b.slot(0x58u));
                    const std::uint32_t cz_l = b.read4(cross_len_z, b.slot(0x58u));
                    const std::uint32_t cy1 = b.read4(cross_len_y_1, b.slot(0x54u));
                    const std::uint32_t cy2 = b.read4(cross_len_y_2, b.slot(0x54u));
                    const std::uint32_t cx1 = b.read4(cross_len_x_1, b.slot(0x50u));
                    const std::uint32_t cx2 = b.read4(cross_len_x_2, b.slot(0x50u));
                    const std::uint32_t clen = b.x87_cross_len(cz_l, cy1, cy2, cx1, cx2);
                    b.write4(store_cross_len, b.slot(0x28u), clen);
                    b.x87_fabs_st0();
                    const std::uint32_t eps2 = b.read4(load_eps_2, epsilon_constant);
                    if (b.x87_eps_gt_abs_st0(eps2)) {
                        b.hit_cross_tiny();
                        (void)b.read4(reload_cross_x_raw, b.slot(0x50u));
                    } else {
                        b.hit_cross_normalize();
                        const std::uint32_t one2 = b.read4(load_one_2, one_constant);
                        const std::uint32_t cl2 = b.read4(reload_cross_len, b.slot(0x28u));
                        const std::uint32_t cxn = b.read4(reload_cross_x_norm, b.slot(0x50u));
                        b.normalize_cross(one2, cl2, cxn);
                    }
                    b.project_2_planes_xy();
                    const std::uint32_t wz = b.read4(p2_work_z, b.slot(0x40u));
                    b.project_2_planes_finish(wz);
                    b.write4(store_slide_z_p2, b.slot(0x64u), b.xmm_bits(1));
                } else {
                    b.hit_project_3_planes();
                }

                const std::uint32_t iter = b.read4(load_slide_iter, b.slot(0x2cu));
                const std::uint32_t next_iter = b.inc_eax_cmp3(iter);
                b.write4(store_slide_iter, b.slot(0x2cu), next_iter);
                if (!b.signed_lt_flag()) break;
            }

            // Blend final surface normal via 1FAD40.
            const std::uint32_t out_n2 = b.read4(arg_out_normal_2, b.slot(0x80u));
            const std::uint32_t pcnt2 = b.read4(load_plane_count_call, b.slot(0x10u));
            b.call_1fad40(out_n2, pcnt2, kept);
        }
    }

    // Phase 5: final push-depth and dynamic object scan.
    const std::uint32_t f_pflags = b.read4(final_phys_flags_1, kept.phys_ctx + 0x18u);
    const std::uint32_t f_cnt = b.read4(final_contact_count_1, kept.havok_entry + 0x8cu);
    const std::uint32_t f_def = b.read4(final_char_def_1, kept.phys_ctx);
    const std::uint32_t f_ctx24 = b.read4(final_ctx_24, kept.phys_ctx + 0x24u);
    const std::uint32_t f_def0c = b.read4(final_def_0c_f, f_def + 0xcu);
    const std::uint32_t has_bit1 = b.final_init_bit1(f_pflags, f_ctx24, f_def0c);
    b.write1(store_has_bit1, b.slot(0x84u), has_bit1);
    const bool has_final = b.final_zero_and_cmp(f_cnt);
    b.write4(init_final_idx, b.slot(0x2cu), 0u);
    if (!has_final) {
        b.hit_final_no_contacts();
    } else {
        b.write4(init_final_off, b.slot(0x24u), 0u);
        bool first_final = true;
        for (;;) {
            if (!first_final) kept.havok_entry = b.read4(reload_havok_final, b.slot(0x78u));
            first_final = false;
            const std::uint32_t cbase = b.read4(final_contacts_ptr, kept.havok_entry + 0x88u);
            const std::uint32_t coff = b.read4(load_final_off_1, b.slot(0x24u));
            const std::uint32_t cdef = b.read4(final_char_def_2, kept.phys_ctx);
            const std::uint32_t cdef_0c = b.read4(final_def_0c_2, cdef + 0xcu);
            kept.contact_ptr = b.add_edi_ebx(cbase, coff);
            const std::uint32_t pf2 = b.read4(final_phys_flags_2, kept.phys_ctx + 0x18u);
            if (!b.call_1fb120_final(cdef_0c, pf2, kept)) {
                b.hit_final_1fb120_false();
            } else {
                const std::uint32_t fnz = b.read4(final_n_z, kept.contact_ptr + 0x30u);
                const std::uint32_t fbz = b.read4(final_base_z, b.slot(0x4cu));
                const std::uint32_t fny = b.read4(final_n_y, kept.contact_ptr + 0x2cu);
                const std::uint32_t fby = b.read4(final_base_y, b.slot(0x48u));
                const std::uint32_t bit1_b = b.read1(load_has_bit1, b.slot(0x84u));
                const bool bit1_nz = b.test_byte_nz(bit1_b);
                b.final_dot_yz(fnz, fbz, fny, fby);
                const std::uint32_t fbx = b.read4(final_base_x, b.slot(0x44u));
                const std::uint32_t fnx = b.read4(final_n_x, kept.contact_ptr + 0x28u);
                const std::uint32_t neg_dot = b.final_dot_x_neg(fbx, fnx);
                if (!bit1_nz) {
                    b.hit_final_no_bit1();
                } else {
                    const std::uint32_t doff = b.read4(load_depth_offset, depth_offset_constant);
                    const std::uint32_t cdepth = b.read4(final_contact_depth, kept.contact_ptr + 0x24u);
                    if (!b.final_depth_gt(doff, cdepth)) {
                        b.hit_final_depth_skip();
                    } else {
                        const std::uint32_t out_p2 = b.read4(arg_out_push_2, b.slot(0x88u));
                        const std::uint32_t cur_p = b.read4(load_out_push_cur, out_p2);
                        if (!b.comiss_gt_xmm0(neg_dot, cur_p)) {
                            b.hit_final_push_not_greater();
                        } else {
                            b.hit_final_push_update();
                            b.write4(store_out_push, out_p2, neg_dot);
                        }
                    }
                }
            }
            const std::uint32_t cobj = b.read4(final_contact_obj, kept.contact_ptr + 0x18u);
            if (b.is_none(cobj)) {
                b.hit_final_no_obj();
            } else {
                const std::uint32_t out_o2 = b.read4(arg_out_obj_2, b.slot(0x8cu));
                const std::uint32_t cur_o = b.read4(load_out_obj_cur, out_o2);
                if (b.is_none(cur_o)) {
                    b.hit_final_obj_first();
                    b.write4(store_out_obj, out_o2, cobj);
                } else {
                    const std::uint32_t otbl = b.read4(obj_table_ptr, object_table_global);
                    const std::uint32_t odata = b.read4(obj_table_data, otbl + 0x44u);
                    const std::uint32_t oidx3 = b.obj_idx_mul3(cobj);
                    const std::uint32_t otype = b.read1(obj_type_byte, odata + oidx3 * 4u + 3u);
                    if (b.obj_type_is_biped(otype)) {
                        b.hit_final_obj_override_biped();
                        b.write4(store_out_obj, out_o2, cobj);
                    } else {
                        b.hit_final_obj_skip();
                    }
                }
            }
            const std::uint32_t off2 = b.read4(load_final_off_2, b.slot(0x24u));
            const std::uint32_t k2 = b.read4(load_final_idx_2, b.slot(0x2cu));
            const std::uint32_t next_off = b.add_edx_stride(off2);
            b.write4(store_final_off, b.slot(0x24u), next_off);
            const std::uint32_t h2 = b.read4(reload_havok_final_step, b.slot(0x78u));
            const std::uint32_t lim2 = b.read4(final_contact_count_2, h2 + 0x8cu);
            const std::uint32_t next_k = b.inc_eax_cmp_ecx(k2, lim2);
            b.write4(store_final_idx, b.slot(0x2cu), next_k);
            if (!b.signed_lt_flag()) break;
        }
    }

    // Final return check.
    const std::uint32_t final_pcnt = b.read4(load_plane_count_ret, b.slot(0x10u));
    if (!b.test_dword_nz(final_pcnt)) {
        b.hit_ret_false_no_planes();
        b.epilogue(false);
        return;
    }
    const std::uint32_t out_n3 = b.read4(arg_out_normal_3, b.slot(0x80u));
    const std::uint32_t rdef = b.read4(ret_char_def, kept.phys_ctx);
    const std::uint32_t rnz = b.read4(ret_out_normal_z, out_n3 + 8u);
    const std::uint32_t rmin = b.read4(ret_def_min_nz, rdef + 0x54u);
    if (!b.comiss_gt(rnz, rmin)) {
        b.hit_ret_false_steep();
        b.epilogue(false);
        return;
    }
    b.hit_ret_true();
    b.epilogue(true);
}

} // namespace halo2::native_character_surface_slide
