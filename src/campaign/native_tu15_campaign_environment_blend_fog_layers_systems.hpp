#pragma once
// Pure native domain logic for campaign environment planar/patchy/sky fog layer blend (1330E0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_blend_fog_layers {

inline constexpr std::uint32_t kMinEpsAddr = 0x46a0ecu;
inline constexpr std::uint32_t kMaxClampThreshAddr = 0x46a188u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kDefaultTransHiAddr = 0x46a440u;
inline constexpr std::uint32_t kDefaultTransLoAddr = 0x46a43cu;
inline constexpr std::uint32_t kClusterHasFogPlaneTarget = 0x171070u;

struct BlendFogState {
    std::uint32_t pad_00[10];
    std::uint32_t atm0_dens;
    std::uint32_t pad_2c[5];
    std::uint32_t atm1_dens;
    std::uint32_t pad_44[2];
    std::uint32_t sky_col[3];
    std::uint32_t sky_dens;
    std::uint32_t out_col[3];
    std::uint32_t out_dens;
    std::uint32_t patchy_tag;
    std::uint32_t patchy_vals[10];
    std::uint32_t pad_98;
    std::uint32_t planar_tag;
    std::uint32_t planar_col[3];
    std::uint32_t planar_dens;
    std::uint32_t planar_start;
    std::uint32_t planar_end;
    std::uint32_t planar_tlo;
    std::uint32_t planar_thi;
    std::uint8_t planar_ov;
    std::uint8_t pad_c1[3];
    std::uint32_t planar_opacity;
    std::uint32_t pad_c8[4];
    std::uint32_t ov_atten;
    std::uint32_t ov_blend;
    std::uint32_t pad_e0[5];
    std::uint32_t plane_n[3];
    std::uint32_t plane_d;
    std::uint32_t pad_104;
    std::uint32_t signed_dist;
    std::uint32_t depth_factor;
    std::uint32_t attenuation;
    std::uint32_t pad_114;
    std::uint32_t transition_alpha;
};
static_assert(offsetof(BlendFogState, atm0_dens) == 0x28u);
static_assert(offsetof(BlendFogState, atm1_dens) == 0x40u);
static_assert(offsetof(BlendFogState, sky_col) == 0x4cu);
static_assert(offsetof(BlendFogState, out_col) == 0x5cu);
static_assert(offsetof(BlendFogState, out_dens) == 0x68u);
static_assert(offsetof(BlendFogState, patchy_tag) == 0x6cu);
static_assert(offsetof(BlendFogState, patchy_vals) == 0x70u);
static_assert(offsetof(BlendFogState, planar_tag) == 0x9cu);
static_assert(offsetof(BlendFogState, signed_dist) == 0x108u);
static_assert(offsetof(BlendFogState, depth_factor) == 0x10cu);
static_assert(offsetof(BlendFogState, attenuation) == 0x110u);
static_assert(offsetof(BlendFogState, transition_alpha) == 0x118u);

namespace campaign_environment_blend_fog_layers {

enum class Access : unsigned {
    planar_dens_r, min_eps_r, max_thresh_r, one_r,
    // inside=true
    pend_neg_r, sdist_in_w, depth_in_w,
    // inside=false
    pn_z_r, pos_z_r, pn_y_r, pos_y_r, pn_x_r, pos_x_r, plane_d_r, sdist_out_w,
    pend_div_r,
    sdist_cmp1_r, depth_out_w, sdist_rel1_r,
    sdist_cmp2_r, op_r, pstart_div_r, atten_out_w,
    arg_cluster_r, planar_tag_call_r,
    sdist_zero_w, depth_zero_w, atten_zero_w,
    // L13320e: patchy override lerp
    planar_tag_ov_r, tag_table_r, tag_def_r, patchy_ov_cnt_r, patchy_ov_ptr_r,
    ov_start_cmp_r, ov_start_rel_r, depth_lerp_r,
    p0_src_r, p0_sub_r, p0_add_r, p0_w,
    p1_src_r, p1_sub_r, p1_add_r, p1_w,
    p2_src_r, p2_sub_r, p2_add_r, p2_w,
    p3_src_r, p3_sub_r, p3_add_r, p3_w,
    p4_src_r, p4_sub_r, p4_add_r, p4_w,
    p5_src_r, p5_sub_r, p5_add_r, p5_w,
    p6_src_r, p6_sub_r, patchy_tag_cmp_r, p6_add_r, p6_w,
    p7_src_r, p7_sub_r, p7_add_r, p7_w,
    p8_src_r, p8_sub_r, p8_add_r, p8_w,
    p9_src_r, p9_sub_r, p9_add_r, p9_w,
    ov_patchy_tag_r, patchy_tag_w,
    // L1333bc: attenuation & transition alpha
    ov_blend_r, planar_ov_flag_r, ov_atten_r, atten_add_r, atten_upd_w,
    def_thi_r, thi_def_w, def_tlo_r, tlo_def_w,
    tlo_r, thi_r, tlo_w, atm0_r, thi_w, atm1_r,
    trans_zero_w, sdist_trans_r, trans_low_w, trans_hi_w,
    trans_inactive_w,
    // L1334aa: composite color/density
    depth_final_r, pdens_final_r, depth_branch_r,
    // depth > 0 branch
    sky_d_a_cmp_r, sky_d_a_rel_r,
    sky_r_a_r, pl_r_a_r,
    sky_g_a_r, out_r_a_w, pl_g_a_r, out_g_a_w,
    pl_b_a_r, sky_b_a_r, out_b_a_w,
    sky_d_inv_r,
    out_d_zero_w, max_thresh_re_r,
    // depth <= 0 branch
    sky_d_b_cmp_r, sky_d_b_rel_r,
    sky_r_b_r, out_r_b_w,
    sky_g_b_r, out_g_b_w,
    sky_b_b_r, out_b_b_w,
    sky_d_b_final_r,
    out_d_final_w,
};

enum class Outcome : unsigned {
    no_planar_sky_only,
    planar_inside_blended,
    planar_outside_blended,
    planar_outside_occluded,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t fog = adapter.fog_ptr();
    const std::uint32_t pd = memory.load32(Access::planar_dens_r, fog + 0xacu);
    const std::uint32_t eps = memory.load32(Access::min_eps_r, kMinEpsAddr);
    const std::uint32_t mth = memory.load32(Access::max_thresh_r, kMaxClampThreshAddr);
    const std::uint32_t one = memory.load32(Access::one_r, kOneFloatAddr);
    const bool has_planar = adapter.init_and_check_planar(pd, eps, mth, one);

    Outcome outcome = Outcome::no_planar_sky_only;
    if (!has_planar) {
        memory.store32(Access::trans_inactive_w, fog + 0x118u, adapter.xmm3_bits());
    } else {
        const bool inside = adapter.is_inside_cl();
        if (inside) {
            outcome = Outcome::planar_inside_blended;
            const std::uint32_t pe = memory.load32(Access::pend_neg_r, fog + 0xb4u);
            memory.store32(Access::sdist_in_w, fog + 0x108u, adapter.neg_f32_xmm1(pe));
            memory.store32(Access::depth_in_w, fog + 0x10cu, adapter.xmm3_bits());
        } else {
            outcome = Outcome::planar_outside_blended;
            const std::uint32_t pos = adapter.pos_ptr();
            const std::uint32_t pnz = memory.load32(Access::pn_z_r, fog + 0xfcu);
            const std::uint32_t pz = memory.load32(Access::pos_z_r, pos + 8u);
            const std::uint32_t pny = memory.load32(Access::pn_y_r, fog + 0xf8u);
            const std::uint32_t py = memory.load32(Access::pos_y_r, pos + 4u);
            const std::uint32_t pnx = memory.load32(Access::pn_x_r, fog + 0xf4u);
            const std::uint32_t px = memory.load32(Access::pos_x_r, pos + 0u);
            const std::uint32_t pld = memory.load32(Access::plane_d_r, fog + 0x100u);
            const std::uint32_t sd = adapter.compute_signed_dist(pnz, pz, pny, py, pnx, px, pld);
            memory.store32(Access::sdist_out_w, fog + 0x108u, sd);

            const std::uint32_t pe = memory.load32(Access::pend_div_r, fog + 0xb4u);
            adapter.compute_depth_clamped(pe);
            const std::uint32_t sd1 = memory.load32(Access::sdist_cmp1_r, fog + 0x108u);
            adapter.cmp_zero_mem(sd1);
            memory.store32(Access::depth_out_w, fog + 0x10cu, adapter.xmm2_bits());
            if (adapter.set_xmm1_xmm0_and_check_le()) {
                adapter.set_xmm1(memory.load32(Access::sdist_rel1_r, fog + 0x108u));
            }
            const std::uint32_t sd2 = memory.load32(Access::sdist_cmp2_r, fog + 0x108u);
            const std::uint32_t op = memory.load32(Access::op_r, fog + 0xc4u);
            const std::uint32_t pst = memory.load32(Access::pstart_div_r, fog + 0xb0u);
            const bool sd_neg = adapter.compute_attenuation_and_check_sd_neg(sd2, op, pst);
            memory.store32(Access::atten_out_w, fog + 0x110u, adapter.xmm1_bits());
            if (sd_neg) {
                const std::uint32_t cl = memory.load32(Access::arg_cluster_r, adapter.esp_off(4u));
                adapter.push_edi();
                const std::uint32_t pt = memory.load32(Access::planar_tag_call_r, fog + 0x9cu);
                if (!adapter.call_cluster_has_fog_plane(cl, pt)) {
                    outcome = Outcome::planar_outside_occluded;
                    memory.store32(Access::sdist_zero_w, fog + 0x108u, adapter.xmm0_bits());
                    memory.store32(Access::depth_zero_w, fog + 0x10cu, adapter.xmm0_bits());
                    memory.store32(Access::atten_zero_w, fog + 0x110u, adapter.xmm0_bits());
                }
            }
        }

        // L13320e: patchy override lerp if planar_tag != -1 and tag.ov_count > 0
        const std::uint32_t ptag = memory.load32(Access::planar_tag_ov_r, fog + 0x9cu);
        if (adapter.not_invalid_eax(ptag)) {
            const std::uint32_t ttbl = memory.load32(Access::tag_table_r, kTagInstancesPtrAddr);
            const std::uint32_t tdef = memory.load32(Access::tag_def_r, ttbl + adapter.compute_tag_off(ptag) + 8u);
            const std::uint32_t ocnt = memory.load32(Access::patchy_ov_cnt_r, tdef + 0x30u);
            if (adapter.gt_zero_i32(ocnt)) {
                const std::uint32_t blk = memory.load32(Access::patchy_ov_ptr_r, tdef + 0x34u);
                const std::uint32_t st0 = memory.load32(Access::ov_start_cmp_r, blk + 0x28u);
                adapter.cmp_xmm0_mem(st0);
                if (!adapter.flags_le()) {
                    adapter.set_xmm2_xmm0();
                } else {
                    const std::uint32_t st1 = memory.load32(Access::ov_start_rel_r, blk + 0x28u);
                    adapter.clamp_ov_start(st1);
                }
                const std::uint32_t dep = memory.load32(Access::depth_lerp_r, fog + 0x10cu);
                if (adapter.compute_ov_weight_positive(dep)) {
                    auto lerp_p = [&](std::uint32_t src_off, std::uint32_t dst_off, Access sr, Access sub_r, Access add_r, Access w_a, bool cmp_ptag) {
                        const std::uint32_t sv = memory.load32(sr, blk + src_off);
                        const std::uint32_t dv1 = memory.load32(sub_r, fog + dst_off);
                        adapter.sub_xmm2(sv, dv1);
                        if (cmp_ptag) {
                            const std::uint32_t pth = memory.load32(Access::patchy_tag_cmp_r, fog + 0x6cu);
                            adapter.cmp_invalid_mem(pth);
                        }
                        const std::uint32_t dv2 = memory.load32(add_r, fog + dst_off);
                        memory.store32(w_a, fog + dst_off, adapter.mul_xmm1_add(dv2));
                    };
                    lerp_p(0x00u, 0x70u, Access::p0_src_r, Access::p0_sub_r, Access::p0_add_r, Access::p0_w, false);
                    lerp_p(0x04u, 0x74u, Access::p1_src_r, Access::p1_sub_r, Access::p1_add_r, Access::p1_w, false);
                    lerp_p(0x08u, 0x78u, Access::p2_src_r, Access::p2_sub_r, Access::p2_add_r, Access::p2_w, false);
                    lerp_p(0x0cu, 0x7cu, Access::p3_src_r, Access::p3_sub_r, Access::p3_add_r, Access::p3_w, false);
                    lerp_p(0x10u, 0x80u, Access::p4_src_r, Access::p4_sub_r, Access::p4_add_r, Access::p4_w, false);
                    lerp_p(0x14u, 0x84u, Access::p5_src_r, Access::p5_sub_r, Access::p5_add_r, Access::p5_w, false);
                    lerp_p(0x18u, 0x88u, Access::p6_src_r, Access::p6_sub_r, Access::p6_add_r, Access::p6_w, true);
                    lerp_p(0x1cu, 0x8cu, Access::p7_src_r, Access::p7_sub_r, Access::p7_add_r, Access::p7_w, false);
                    lerp_p(0x20u, 0x90u, Access::p8_src_r, Access::p8_sub_r, Access::p8_add_r, Access::p8_w, false);
                    lerp_p(0x24u, 0x94u, Access::p9_src_r, Access::p9_sub_r, Access::p9_add_r, Access::p9_w, false);
                    if (adapter.flags_zf()) {
                        const std::uint32_t new_pt = memory.load32(Access::ov_patchy_tag_r, blk + 0x30u);
                        memory.store32(Access::patchy_tag_w, fog + 0x6cu, new_pt);
                    }
                }
            }
        }

        // L1333bc: attenuation update + planar transition bounds
        const std::uint32_t ob = memory.load32(Access::ov_blend_r, fog + 0xdcu);
        const std::uint8_t pov = memory.load8(Access::planar_ov_flag_r, fog + 0xc0u);
        const bool pov_nz = adapter.test_al_nonzero(pov);
        const std::uint32_t oa = memory.load32(Access::ov_atten_r, fog + 0xd8u);
        const std::uint32_t at0 = memory.load32(Access::atten_add_r, fog + 0x110u);
        memory.store32(Access::atten_upd_w, fog + 0x110u, adapter.fma_atten(ob, oa, at0));
        if (pov_nz) {
            memory.store32(Access::thi_def_w, fog + 0xbcu, adapter.set_xmm1_ret(memory.load32(Access::def_thi_r, kDefaultTransHiAddr)));
            memory.store32(Access::tlo_def_w, fog + 0xb8u, adapter.set_xmm1_ret(memory.load32(Access::def_tlo_r, kDefaultTransLoAddr)));
        }
        const std::uint32_t tlo = memory.load32(Access::tlo_r, fog + 0xb8u);
        adapter.clamp_tlo_nonneg(tlo);
        const std::uint32_t thi = memory.load32(Access::thi_r, fog + 0xbcu);
        adapter.clamp_thi_above_tlo(thi);
        memory.store32(Access::tlo_w, fog + 0xb8u, adapter.xmm4_bits());
        adapter.finish_clamp_thi();
        const std::uint32_t a0d = memory.load32(Access::atm0_r, fog + 0x28u);
        adapter.cmp_gt_zero(a0d);
        memory.store32(Access::thi_w, fog + 0xbcu, adapter.xmm2_bits());
        bool any_atm = adapter.flags_gt();
        if (!any_atm) {
            const std::uint32_t a1d = memory.load32(Access::atm1_r, fog + 0x40u);
            any_atm = adapter.cmp_gt_zero_ret(a1d);
        }
        if (!any_atm) {
            memory.store32(Access::trans_zero_w, fog + 0x118u, adapter.xmm0_bits());
        } else {
            const std::uint32_t sd = memory.load32(Access::sdist_trans_r, fog + 0x108u);
            if (adapter.compute_trans_alpha_low(sd)) {
                memory.store32(Access::trans_low_w, fog + 0x118u, adapter.xmm1_bits());
            } else {
                memory.store32(Access::trans_hi_w, fog + 0x118u, adapter.xmm1_bits());
            }
        }
    }

    // L1334aa: composite sky + planar color & density
    const std::uint32_t dep_f = memory.load32(Access::depth_final_r, fog + 0x10cu);
    const std::uint32_t pd_f = memory.load32(Access::pdens_final_r, fog + 0xacu);
    adapter.compute_clamped_planar_weight(dep_f, pd_f);
    const std::uint32_t dep_b = memory.load32(Access::depth_branch_r, fog + 0x10cu);
    if (adapter.cmp_gt_zero_ret(dep_b)) {
        const std::uint32_t sd0 = memory.load32(Access::sky_d_a_cmp_r, fog + 0x58u);
        adapter.cmp_xmm0_mem(sd0);
        if (!adapter.flags_le()) {
            adapter.set_xmm4_xmm0();
        } else {
            adapter.clamp_xmm4_one(memory.load32(Access::sky_d_a_rel_r, fog + 0x58u));
        }
        adapter.compute_inv_planar_weight();
        const std::uint32_t sr = memory.load32(Access::sky_r_a_r, fog + 0x4cu);
        const std::uint32_t pr = memory.load32(Access::pl_r_a_r, fog + 0xa0u);
        adapter.blend_channel_r(sr, pr);
        const std::uint32_t sg = memory.load32(Access::sky_g_a_r, fog + 0x50u);
        adapter.set_xmm7(sg);
        memory.store32(Access::out_r_a_w, fog + 0x5cu, adapter.xmm1_bits());
        const std::uint32_t pg = memory.load32(Access::pl_g_a_r, fog + 0xa4u);
        memory.store32(Access::out_g_a_w, fog + 0x60u, adapter.blend_channel_g(pg));
        const std::uint32_t pb = memory.load32(Access::pl_b_a_r, fog + 0xa8u);
        const std::uint32_t sb = memory.load32(Access::sky_b_a_r, fog + 0x54u);
        memory.store32(Access::out_b_a_w, fog + 0x64u, adapter.blend_channel_b(pb, sb));

        const std::uint32_t sd_inv = memory.load32(Access::sky_d_inv_r, fog + 0x58u);
        const int dens_case = adapter.compute_composite_density(sd_inv);
        if (dens_case == 0) {
            memory.store32(Access::out_d_zero_w, fog + 0x68u, adapter.xmm1_bits());
            adapter.finish_early();
            return outcome;
        } else if (dens_case == 1) {
            const std::uint32_t mt2 = memory.load32(Access::max_thresh_re_r, kMaxClampThreshAddr);
            adapter.snap_density_one_if_gt(mt2);
        } else {
            adapter.set_xmm1_xmm3();
        }
    } else {
        const std::uint32_t sd0 = memory.load32(Access::sky_d_b_cmp_r, fog + 0x58u);
        adapter.cmp_xmm0_mem(sd0);
        if (!adapter.flags_le()) {
            adapter.set_xmm2_xmm0();
        } else {
            adapter.clamp_xmm2_one(memory.load32(Access::sky_d_b_rel_r, fog + 0x58u));
        }
        memory.store32(Access::out_r_b_w, fog + 0x5cu, adapter.scale_clamp_unit(memory.load32(Access::sky_r_b_r, fog + 0x4cu)));
        memory.store32(Access::out_g_b_w, fog + 0x60u, adapter.scale_clamp_unit(memory.load32(Access::sky_g_b_r, fog + 0x50u)));
        memory.store32(Access::out_b_b_w, fog + 0x64u, adapter.scale_clamp_unit(memory.load32(Access::sky_b_b_r, fog + 0x54u)));
        const std::uint32_t sdf = memory.load32(Access::sky_d_b_final_r, fog + 0x58u);
        if (adapter.clamp_sky_density_final(sdf)) {
            memory.store32(Access::out_d_zero_w, fog + 0x68u, adapter.xmm1_bits());
            adapter.finish_early();
            return outcome;
        }
    }

    memory.store32(Access::out_d_final_w, fog + 0x68u, adapter.xmm1_bits());
    adapter.finish_late();
    return outcome;
}

} // namespace campaign_environment_blend_fog_layers
} // namespace halo2::native_campaign_environment_blend_fog_layers
