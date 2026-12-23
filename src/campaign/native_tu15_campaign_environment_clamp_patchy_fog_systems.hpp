#pragma once
// Pure native domain logic for campaign environment patchy fog parameter clamp (1336C0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_clamp_patchy_fog {

inline constexpr std::uint32_t kMinEpsilonAddr = 0x46a0ecu;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kMaxClampThreshAddr = 0x46a188u;
inline constexpr std::uint32_t kDefaultColorPtrAddr = 0x474c34u;

struct PatchyFogBlock {
    std::uint32_t pad_00[27];
    std::uint32_t tag_handle;
    std::uint32_t color_lo[3];
    std::uint32_t color_hi[3];
    std::uint32_t density_max;
    std::uint32_t density_min;
    std::uint32_t dist_start;
    std::uint32_t dist_end;
};
static_assert(offsetof(PatchyFogBlock, tag_handle) == 0x6cu);
static_assert(offsetof(PatchyFogBlock, color_lo) == 0x70u);
static_assert(offsetof(PatchyFogBlock, color_hi) == 0x7cu);
static_assert(offsetof(PatchyFogBlock, density_max) == 0x88u);
static_assert(offsetof(PatchyFogBlock, density_min) == 0x8cu);
static_assert(offsetof(PatchyFogBlock, dist_start) == 0x90u);
static_assert(offsetof(PatchyFogBlock, dist_end) == 0x94u);

namespace campaign_environment_clamp_patchy_fog {

enum class Access : unsigned {
    tag_handle_r,
    density_min_check_r,
    min_eps_r,
    dist_end_check_r,
    c0_cmp_r, one_const_r, c0_reload_r, c0_reload2_r,
    c1_cmp_r, c0_w, c1_reload_r, c1_reload2_r,
    c2_cmp_r, c1_w, c2_reload_r, c2_reload2_r,
    c3_cmp_r, c2_w, c3_reload_r, c3_reload2_r,
    c4_cmp_r, c3_w, c4_reload_r, c4_reload2_r,
    c5_cmp_r, c4_w, c5_reload_r, c5_reload2_r,
    c6_cmp_r, c5_w, c6_reload_r, c6_reload2_r,
    dmin_cmp_r, c6_w, dmin_reload_r,
    dstart_r, dend_cmp_r, dmin_w, dend_reload_r,
    max_thresh_r, dend_w, dmin_clamp_one_w,
    dmin_zero_w,
    dmin_final_r,
    def_col_ptr_r,
    def_r_lo_r, col_lo_r_w,
    def_g_lo_r, col_lo_g_w,
    def_b_lo_r, col_lo_b_w,
    def_r_hi_r, col_hi_r_w,
    def_g_hi_r, col_hi_g_w,
    def_b_hi_r, col_hi_b_w,
    zero_dmax_w, zero_dmin_w, zero_dstart_w, zero_dend_w,
};

enum class Outcome : unsigned {
    clamped_active,
    reset_default,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t fog = adapter.fog_ptr();
    const std::uint32_t th = memory.load32(Access::tag_handle_r, fog + offsetof(PatchyFogBlock, tag_handle));
    bool active = adapter.tag_is_valid(th);
    if (active) {
        const std::uint32_t dm = memory.load32(Access::density_min_check_r, fog + offsetof(PatchyFogBlock, density_min));
        const std::uint32_t eps = memory.load32(Access::min_eps_r, kMinEpsilonAddr);
        active = adapter.gt_eps_init(dm, eps);
    }
    if (active) {
        const std::uint32_t de = memory.load32(Access::dist_end_check_r, fog + offsetof(PatchyFogBlock, dist_end));
        active = adapter.gt_xmm4(de);
    }

    if (active) {
        adapter.zero_xmm1();
        // Note: each store happens right AFTER the next slot's compare!
        const std::uint32_t v0 = memory.load32(Access::c0_cmp_r, fog + 0x70u);
        const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
        adapter.cmp_zero_and_load_one(v0, one);
        if (!adapter.flags_le_zero()) {
            adapter.set_xmm0_xmm1();
        } else {
            const std::uint32_t r1 = memory.load32(Access::c0_reload_r, fog + 0x70u);
            if (!adapter.cmp_gt_one(r1)) adapter.set_xmm0(memory.load32(Access::c0_reload2_r, fog + 0x70u));
        }

        auto step_clamp = [&](std::uint32_t next_off, std::uint32_t prev_off,
                              Access cmp_a, Access prev_w, Access rel1_a, Access rel2_a) {
            const std::uint32_t vn = memory.load32(cmp_a, fog + next_off);
            adapter.cmp_zero_only(vn);
            memory.store32(prev_w, fog + prev_off, adapter.xmm0_bits());
            if (!adapter.flags_le_zero()) {
                adapter.set_xmm0_xmm1();
            } else {
                const std::uint32_t r1 = memory.load32(rel1_a, fog + next_off);
                if (!adapter.cmp_gt_one(r1)) adapter.set_xmm0(memory.load32(rel2_a, fog + next_off));
            }
        };
        step_clamp(0x74u, 0x70u, Access::c1_cmp_r, Access::c0_w, Access::c1_reload_r, Access::c1_reload2_r);
        step_clamp(0x78u, 0x74u, Access::c2_cmp_r, Access::c1_w, Access::c2_reload_r, Access::c2_reload2_r);
        step_clamp(0x7cu, 0x78u, Access::c3_cmp_r, Access::c2_w, Access::c3_reload_r, Access::c3_reload2_r);
        step_clamp(0x80u, 0x7cu, Access::c4_cmp_r, Access::c3_w, Access::c4_reload_r, Access::c4_reload2_r);
        step_clamp(0x84u, 0x80u, Access::c5_cmp_r, Access::c4_w, Access::c5_reload_r, Access::c5_reload2_r);
        step_clamp(0x88u, 0x84u, Access::c6_cmp_r, Access::c5_w, Access::c6_reload_r, Access::c6_reload2_r);

        // L133809: compare clamped dmax (xmm0) against dmin ([0x8c]), store dmax ([0x88])
        const std::uint32_t dm0 = memory.load32(Access::dmin_cmp_r, fog + 0x8cu);
        adapter.cmp_xmm0_mem(dm0);
        memory.store32(Access::c6_w, fog + 0x88u, adapter.xmm0_bits());
        if (!adapter.flags_le_zero()) {
            adapter.set_xmm2_xmm0();
        } else {
            const std::uint32_t dm1 = memory.load32(Access::dmin_reload_r, fog + 0x8cu);
            adapter.clamp_dmin_to_one(dm1);
        }

        // L133832: dist_end >= dist_start + eps; store dmin ([0x8c])
        const std::uint32_t ds = memory.load32(Access::dstart_r, fog + 0x90u);
        const std::uint32_t de0 = memory.load32(Access::dend_cmp_r, fog + 0x94u);
        adapter.add_eps_and_cmp_dend(ds, de0);
        memory.store32(Access::dmin_w, fog + 0x8cu, adapter.xmm2_bits());
        if (adapter.flags_le_zero()) {
            const std::uint32_t de1 = memory.load32(Access::dend_reload_r, fog + 0x94u);
            adapter.set_xmm0(de1);
        }

        // L133857: if xmm2 > max_thresh -> write 1.0f to dmin
        const std::uint32_t mth = memory.load32(Access::max_thresh_r, kMaxClampThreshAddr);
        const bool snap_one = adapter.cmp_xmm2_gt(mth);
        memory.store32(Access::dend_w, fog + 0x94u, adapter.xmm0_bits());
        if (snap_one) {
            memory.store32(Access::dmin_clamp_one_w, fog + 0x8cu, adapter.xmm3_bits());
        }
    } else {
        adapter.zero_xmm1();
        memory.store32(Access::dmin_zero_w, fog + 0x8cu, adapter.xmm1_bits());
    }

    // L13387d: if dmin == 0.0f -> reset patchy fog colors to default and zero scalars
    const std::uint32_t df = memory.load32(Access::dmin_final_r, fog + 0x8cu);
    if (!adapter.ucomiss_eq_zero(df)) {
        adapter.finish_no_reset();
        return Outcome::clamped_active;
    }

    const std::uint32_t def_base = memory.load32(Access::def_col_ptr_r, kDefaultColorPtrAddr);
    const std::uint32_t def_rgb = adapter.enter_reset_copy(def_base);
    const std::uint32_t r0 = memory.load32(Access::def_r_lo_r, def_rgb + 0u);
    const std::uint32_t dst_lo = adapter.set_edx_off(fog, 0x70u);
    memory.store32(Access::col_lo_r_w, dst_lo + 0u, r0);
    const std::uint32_t g0 = memory.load32(Access::def_g_lo_r, def_rgb + 4u);
    memory.store32(Access::col_lo_g_w, dst_lo + 4u, g0);
    const std::uint32_t b0 = memory.load32(Access::def_b_lo_r, def_rgb + 8u);
    memory.store32(Access::col_lo_b_w, dst_lo + 8u, b0);

    const std::uint32_t r1 = memory.load32(Access::def_r_hi_r, def_rgb + 0u);
    const std::uint32_t dst_hi = adapter.set_edx_off(fog, 0x7cu);
    memory.store32(Access::col_hi_r_w, dst_hi + 0u, r1);
    const std::uint32_t g1 = memory.load32(Access::def_g_hi_r, def_rgb + 4u);
    memory.store32(Access::col_hi_g_w, dst_hi + 4u, g1);
    const std::uint32_t b1 = memory.load32(Access::def_b_hi_r, def_rgb + 8u);
    adapter.pop_edi_reset();
    memory.store32(Access::col_hi_b_w, dst_hi + 8u, b1);

    const std::uint32_t z = adapter.xmm1_bits();
    memory.store32(Access::zero_dmax_w, fog + 0x88u, z);
    memory.store32(Access::zero_dmin_w, fog + 0x8cu, z);
    memory.store32(Access::zero_dstart_w, fog + 0x90u, z);
    memory.store32(Access::zero_dend_w, fog + 0x94u, z);
    adapter.finish_reset();
    return Outcome::reset_default;
}

} // namespace campaign_environment_clamp_patchy_fog
} // namespace halo2::native_campaign_environment_clamp_patchy_fog
