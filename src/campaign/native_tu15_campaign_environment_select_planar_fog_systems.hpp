#pragma once
// Pure native domain logic for campaign environment planar fog selection (1329B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_select_planar_fog {

inline constexpr std::uint32_t kBspGlobalsPtrAddr = 0x4ecc18u;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kMinOpacityConstAddr = 0x46a0dcu;
inline constexpr std::uint32_t kOneFloatConstAddr = 0x46a0d0u;
inline constexpr std::uint32_t kResolveFogPaletteTarget = 0x1343b0u;

struct PlanarFogEvalState {
    std::uint32_t pad_00[39];
    std::uint32_t planar_tag_handle;
    std::uint32_t planar_color[3];
    std::uint32_t planar_density;
    std::uint32_t planar_start;
    std::uint32_t planar_end;
    std::uint32_t planar_trans_lo;
    std::uint32_t planar_trans_hi;
    std::uint8_t planar_use_override;
    std::uint8_t pad_c1[3];
    std::uint32_t planar_opacity;
    std::uint32_t override_color[3];
    std::uint32_t override_density;
    std::uint32_t pad_d8;
    std::uint32_t override_blend;
    std::uint32_t pad_e0[5];
    std::uint32_t plane_normal[3];
    std::uint32_t plane_d;
    std::uint8_t has_plane;
};
static_assert(offsetof(PlanarFogEvalState, planar_tag_handle) == 0x9cu);
static_assert(offsetof(PlanarFogEvalState, planar_color) == 0xa0u);
static_assert(offsetof(PlanarFogEvalState, planar_density) == 0xacu);
static_assert(offsetof(PlanarFogEvalState, planar_use_override) == 0xc0u);
static_assert(offsetof(PlanarFogEvalState, planar_opacity) == 0xc4u);
static_assert(offsetof(PlanarFogEvalState, override_color) == 0xc8u);
static_assert(offsetof(PlanarFogEvalState, override_blend) == 0xdcu);
static_assert(offsetof(PlanarFogEvalState, plane_normal) == 0xf4u);
static_assert(offsetof(PlanarFogEvalState, plane_d) == 0x100u);
static_assert(offsetof(PlanarFogEvalState, has_plane) == 0x104u);

namespace campaign_environment_select_planar_fog {

enum class Access : unsigned {
    bsp_ptr_1_r,
    arg_fwd_r,
    fwd_x_r,
    arg_pos_r,
    bsp_clusters_r,
    plane_x_w,
    fwd_y_r, plane_y_w,
    fwd_z_r, plane_z_w,
    pn_z_r, pos_z_r,
    pn_y_r, pos_y_r,
    pos_x_r, pn_x_r,
    plane_d_w,
    cluster_planar_idx_r,
    local_inside_zero_w,
    bsp_ptr_2_r, bsp_planar_tbl_r, scen_ptr_r, pal_idx_r, scen_pal_count_r, scen_pal_base_r,
    pal_tag_handle_r,
    pal_p0_r, pal_p0_w, pal_p1_r, pal_p1_w, pal_p2_r, pal_p2_w, pal_p3_r, pal_p3_w, has_plane_pal_w,
    cluster_atm_idx_r,
    atm_tag_handle_r, local_inside_one_w,
    tag_table_ptr_r, tag_def_ptr_r,
    local_inside_copy_r, local_under_init_w,
    has_plane_check_r, planar_ov_one_w,
    dp_pn_z_r, dp_pos_z_r, dp_pn_y_r, dp_pos_y_r, dp_pos_x_r, dp_pn_x_r, dp_plane_d_r,
    local_under_set_w,
    tag_flags_r,
    local_under_check_r,
    planar_tag_w,
    min_opacity_r,
    tag_col0_r, planar_col0_w,
    tag_col1_r, planar_col1_w,
    tag_col2_r, planar_col2_w,
    tag_start_r, planar_start_w,
    tag_end_r, planar_end_w,
    tag_dens_r, planar_dens_w,
    tag_tlo_r, planar_tlo_w,
    tag_thi_r, planar_thi_w,
    tag_op_cmp_r, tag_op_rel_r, one_const_r,
    planar_opacity_w,
    arg_fwd2_r, fwd2_x_r, pstart_cmp_r, pend_cmp_r,
    plane2_x_w, fwd2_y_r, plane2_y_w, fwd2_z_r, plane2_z_w,
    pend_sel_r, plane2_d_w, has_plane_2_w,
    tag_thi_cmp_r, tag_tlo_cmp_r, planar_ov_zero_w,
    override_blend_r,
    local_ret_r,
    ov_c0_r, pl_c0_sub_r, pl_c0_add_r, pl_c0_w,
    ov_c1_r, pl_c1_sub_r, pl_c1_add_r, pl_c1_w,
    ov_c2_r, pl_c2_sub_r, pl_c2_add_r, pl_c2_w,
    ov_d_r, pl_d_sub_r, pl_d_add_r, pl_d_w,
    has_plane_ov_w,
};

enum class Outcome : unsigned {
    no_planar_fog,
    planar_from_plane_palette,
    planar_from_cluster_volume,
    planar_with_override_blend,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t fog = adapter.fog_ptr();
    adapter.enter_push_ecx();
    const std::uint32_t bsp1 = memory.load32(Access::bsp_ptr_1_r, kBspGlobalsPtrAddr);
    const std::uint32_t cluster_off = adapter.mul_cluster_stride();
    const std::uint32_t fwd_ptr = memory.load32(Access::arg_fwd_r, adapter.esp_off(0xcu));
    adapter.push_ebx();
    const std::uint32_t fx = memory.load32(Access::fwd_x_r, fwd_ptr + 0u);
    adapter.push_ebp();
    const std::uint32_t pos_ptr = memory.load32(Access::arg_pos_r, adapter.esp_off(0x10u));
    adapter.push_edi();
    const std::uint32_t cluster_base = memory.load32(Access::bsp_clusters_r, bsp1 + 0xa0u);
    const std::uint32_t cluster = adapter.add_cluster_base(cluster_off, cluster_base);
    const std::uint32_t plane = adapter.set_edi_ecx_plane(fog);
    memory.store32(Access::plane_x_w, plane + 0u, fx);
    const std::uint32_t fy = memory.load32(Access::fwd_y_r, fwd_ptr + 4u);
    memory.store32(Access::plane_y_w, plane + 4u, fy);
    const std::uint32_t fz = memory.load32(Access::fwd_z_r, fwd_ptr + 8u);
    memory.store32(Access::plane_z_w, plane + 8u, fz);

    // Dot product plane_normal . pos -> plane_d
    const std::uint32_t pnz = memory.load32(Access::pn_z_r, plane + 8u);
    const std::uint32_t posz = memory.load32(Access::pos_z_r, pos_ptr + 8u);
    const std::uint32_t pny = memory.load32(Access::pn_y_r, plane + 4u);
    const std::uint32_t posy = memory.load32(Access::pos_y_r, pos_ptr + 4u);
    const std::uint32_t posx = memory.load32(Access::pos_x_r, pos_ptr + 0u);
    const std::uint32_t pnx = memory.load32(Access::pn_x_r, plane + 0u);
    const std::uint32_t pd = adapter.dot_plane_and_zero_xmm1(pnz, posz, pny, posy, posx, pnx);
    memory.store32(Access::plane_d_w, plane + 0xcu, pd);

    const std::uint8_t pidx = memory.load8(Access::cluster_planar_idx_r, cluster + 0x71u);
    const bool has_pidx = adapter.cmp_idx_not_ff(pidx);
    memory.store8(Access::local_inside_zero_w, adapter.esp_off(0x14u), 0u);
    adapter.set_bl_one();

    bool have_tag = false;
    bool from_volume = false;
    std::uint32_t tag_handle = 0xffffffffu;

    if (has_pidx) {
        const std::uint32_t sx = adapter.sign_extend_idx(pidx);
        const std::uint32_t bsp2 = memory.load32(Access::bsp_ptr_2_r, kBspGlobalsPtrAddr);
        const std::uint32_t ptbl = memory.load32(Access::bsp_planar_tbl_r, bsp2 + 0x68u);
        const std::uint32_t scen = memory.load32(Access::scen_ptr_r, kScenarioPtrAddr);
        const std::uint32_t pentry = adapter.test_scen_and_plane_entry(scen, ptbl, sx);
        const std::uint16_t pal_i16 = memory.load16(Access::pal_idx_r, pentry + 0u);
        const std::uint32_t pal_i = adapter.sign_extend_pal_idx(pal_i16);
        if (scen != 0u && adapter.pal_idx_nonneg(pal_i)) {
            const std::uint32_t scnt = memory.load32(Access::scen_pal_count_r, scen + 0x348u);
            if (adapter.pal_idx_in_range(pal_i, scnt)) {
                const std::uint32_t sbase = memory.load32(Access::scen_pal_base_r, scen + 0x34cu);
                const std::uint32_t pal_ptr = adapter.compute_pal_ptr(pal_i, sbase);
                if (pal_ptr != 0u) {
                    tag_handle = memory.load32(Access::pal_tag_handle_r, pal_ptr + 8u);
                    const std::uint32_t psrc = adapter.advance_pentry(pentry);
                    const std::uint32_t w0 = memory.load32(Access::pal_p0_r, psrc + 0u);
                    adapter.set_eax_edi(plane);
                    memory.store32(Access::pal_p0_w, plane + 0u, w0);
                    const std::uint32_t w1 = memory.load32(Access::pal_p1_r, psrc + 4u);
                    memory.store32(Access::pal_p1_w, plane + 4u, w1);
                    const std::uint32_t w2 = memory.load32(Access::pal_p2_r, psrc + 8u);
                    memory.store32(Access::pal_p2_w, plane + 8u, w2);
                    const std::uint32_t w3 = memory.load32(Access::pal_p3_r, psrc + 0xcu);
                    adapter.set_bl_one();
                    memory.store32(Access::pal_p3_w, plane + 0xcu, w3);
                    memory.store8(Access::has_plane_pal_w, fog + offsetof(PlanarFogEvalState, has_plane), 1u);
                    have_tag = true;
                }
            }
        }
    } else {
        const std::uint8_t aidx = memory.load8(Access::cluster_atm_idx_r, cluster + 0x70u);
        if (adapter.check_atm_idx(aidx)) {
            const std::uint32_t pal_ptr = adapter.call_resolve_palette(aidx);
            if (pal_ptr != 0u) {
                tag_handle = memory.load32(Access::atm_tag_handle_r, pal_ptr + 8u);
                memory.store8(Access::local_inside_one_w, adapter.esp_off(0x14u), 1u);
                have_tag = true;
                from_volume = true;
            }
        }
    }

    bool applied = false;
    if (have_tag && adapter.tag_not_invalid(tag_handle)) {
        const std::uint32_t ttbl = memory.load32(Access::tag_table_ptr_r, kTagInstancesPtrAddr);
        const std::uint32_t toff = adapter.compute_tag_off(tag_handle);
        const std::uint32_t tdef = memory.load32(Access::tag_def_ptr_r, ttbl + toff + 8u);
        const std::uint8_t ins = memory.load8(Access::local_inside_copy_r, adapter.esp_off(0x14u));
        memory.store8(Access::local_under_init_w, adapter.esp_off(0xfu), ins);
        const std::uint8_t hp = memory.load8(Access::has_plane_check_r, fog + offsetof(PlanarFogEvalState, has_plane));
        const bool hp_nz = adapter.test_dl_nonzero(hp);
        memory.store8(Access::planar_ov_one_w, fog + offsetof(PlanarFogEvalState, planar_use_override), 1u);
        if (hp_nz) {
            const std::uint32_t pnz2 = memory.load32(Access::dp_pn_z_r, plane + 8u);
            const std::uint32_t pz2 = memory.load32(Access::dp_pos_z_r, pos_ptr + 8u);
            const std::uint32_t pny2 = memory.load32(Access::dp_pn_y_r, plane + 4u);
            const std::uint32_t py2 = memory.load32(Access::dp_pos_y_r, pos_ptr + 4u);
            const std::uint32_t px2 = memory.load32(Access::dp_pos_x_r, pos_ptr + 0u);
            const std::uint32_t pnx2 = memory.load32(Access::dp_pn_x_r, plane + 0u);
            const std::uint32_t pd2 = memory.load32(Access::dp_plane_d_r, plane + 0xcu);
            if (adapter.is_below_plane(pnz2, pz2, pny2, py2, px2, pnx2, pd2)) {
                memory.store8(Access::local_under_set_w, adapter.esp_off(0xfu), 1u);
            }
        }
        const std::uint16_t tflags = memory.load16(Access::tag_flags_r, tdef + 0u);
        bool reject = adapter.flag_bit4_set(tflags);
        if (!reject && adapter.flag_bit5_set(tflags)) {
            const std::uint8_t u = memory.load8(Access::local_under_check_r, adapter.esp_off(0xfu));
            reject = adapter.is_zero_bl(u);
        }
        if (!reject) {
            applied = true;
            memory.store32(Access::planar_tag_w, fog + offsetof(PlanarFogEvalState, planar_tag_handle), tag_handle);
            const std::uint32_t min_op = memory.load32(Access::min_opacity_r, kMinOpacityConstAddr);
            const std::uint32_t csrc = adapter.init_min_op_and_col_src(min_op, tdef);
            const std::uint32_t c0 = memory.load32(Access::tag_col0_r, csrc + 0u);
            const std::uint32_t cdst = adapter.set_ebx_col_dst(fog);
            memory.store32(Access::planar_col0_w, cdst + 0u, c0);
            const std::uint32_t c1 = memory.load32(Access::tag_col1_r, csrc + 4u);
            memory.store32(Access::planar_col1_w, cdst + 4u, c1);
            const std::uint32_t c2 = memory.load32(Access::tag_col2_r, csrc + 8u);
            memory.store32(Access::planar_col2_w, cdst + 8u, c2);

            memory.store32(Access::planar_start_w, fog + 0xb0u, memory.load32(Access::tag_start_r, tdef + 0x10u));
            memory.store32(Access::planar_end_w, fog + 0xb4u, memory.load32(Access::tag_end_r, tdef + 0x14u));
            memory.store32(Access::planar_dens_w, fog + 0xacu, memory.load32(Access::tag_dens_r, tdef + 0xcu));
            memory.store32(Access::planar_tlo_w, fog + 0xb8u, memory.load32(Access::tag_tlo_r, tdef + 0x18u));
            memory.store32(Access::planar_thi_w, fog + 0xbcu, memory.load32(Access::tag_thi_r, tdef + 0x1cu));

            const std::uint32_t op0 = memory.load32(Access::tag_op_cmp_r, tdef + 0x20u);
            if (adapter.cmp_min_op_le(op0)) {
                const std::uint32_t op1 = memory.load32(Access::tag_op_rel_r, tdef + 0x20u);
                const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatConstAddr);
                adapter.clamp_op_one(op1, one);
            }
            const bool hp_is_zero = adapter.test_dl_zero(hp);
            memory.store32(Access::planar_opacity_w, fog + offsetof(PlanarFogEvalState, planar_opacity), adapter.xmm0_bits());
            if (hp_is_zero) {
                const std::uint32_t fwd2 = memory.load32(Access::arg_fwd2_r, adapter.esp_off(0x18u));
                const std::uint32_t fx2 = memory.load32(Access::fwd2_x_r, fwd2 + 0u);
                const std::uint32_t ps = memory.load32(Access::pstart_cmp_r, fog + 0xb0u);
                const std::uint32_t pe = memory.load32(Access::pend_cmp_r, fog + 0xb4u);
                const bool ps_gt_pe = adapter.cmp_ps_gt_pe(ps, pe);
                memory.store32(Access::plane2_x_w, plane + 0u, fx2);
                const std::uint32_t fy2 = memory.load32(Access::fwd2_y_r, fwd2 + 4u);
                memory.store32(Access::plane2_y_w, plane + 4u, fy2);
                const std::uint32_t fz2 = memory.load32(Access::fwd2_z_r, fwd2 + 8u);
                memory.store32(Access::plane2_z_w, plane + 8u, fz2);
                if (!ps_gt_pe) {
                    adapter.set_xmm0(memory.load32(Access::pend_sel_r, fog + 0xb4u));
                }
                memory.store32(Access::plane2_d_w, fog + 0x100u, adapter.xmm0_bits());
                memory.store8(Access::has_plane_2_w, fog + 0x104u, 1u);
            }
            const std::uint32_t thi = memory.load32(Access::tag_thi_cmp_r, tdef + 0x1cu);
            const std::uint32_t tlo = memory.load32(Access::tag_tlo_cmp_r, tdef + 0x18u);
            if (adapter.cmp_gt_f32(thi, tlo)) {
                memory.store8(Access::planar_ov_zero_w, fog + 0xc0u, 0u);
            }
        }
    }

    // L132c11: optional override blend lerp
    const std::uint32_t blend = memory.load32(Access::override_blend_r, fog + offsetof(PlanarFogEvalState, override_blend));
    adapter.cmp_blend_gt_zero(blend);
    const std::uint8_t ret_al = memory.load8(Access::local_ret_r, adapter.esp_off(0x14u));
    const bool do_lerp = adapter.pop_saved_and_check_blend(ret_al);
    if (do_lerp) {
        auto lerp_slot = [&](std::uint32_t ov_off, std::uint32_t dst_off, Access ov_a, Access sub_a, Access add_a, Access w_a) {
            const std::uint32_t ov = memory.load32(ov_a, fog + ov_off);
            const std::uint32_t cur1 = memory.load32(sub_a, fog + dst_off);
            const std::uint32_t cur2 = memory.load32(add_a, fog + dst_off);
            memory.store32(w_a, fog + dst_off, adapter.lerp_xmm0(ov, cur1, cur2));
        };
        lerp_slot(0xc8u, 0xa0u, Access::ov_c0_r, Access::pl_c0_sub_r, Access::pl_c0_add_r, Access::pl_c0_w);
        lerp_slot(0xccu, 0xa4u, Access::ov_c1_r, Access::pl_c1_sub_r, Access::pl_c1_add_r, Access::pl_c1_w);
        lerp_slot(0xd0u, 0xa8u, Access::ov_c2_r, Access::pl_c2_sub_r, Access::pl_c2_add_r, Access::pl_c2_w);
        lerp_slot(0xd4u, 0xacu, Access::ov_d_r, Access::pl_d_sub_r, Access::pl_d_add_r, Access::pl_d_w);
        memory.store8(Access::has_plane_ov_w, fog + 0x104u, 1u);
    }

    adapter.finish();
    if (do_lerp) return Outcome::planar_with_override_blend;
    if (!applied) return Outcome::no_planar_fog;
    return from_volume ? Outcome::planar_from_cluster_volume : Outcome::planar_from_plane_palette;
}

} // namespace campaign_environment_select_planar_fog
} // namespace halo2::native_campaign_environment_select_planar_fog
