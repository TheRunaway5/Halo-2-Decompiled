#pragma once
// Pure native domain logic for campaign environment fog mode classification (1338F0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_classify_fog_mode {

inline constexpr std::uint32_t kOneFloatConstAddr = 0x46a0d0u;

struct FogEvalLayout {
    std::uint32_t pad_00[7];
    std::uint32_t atm0_color[3];
    std::uint32_t atm0_density;
    std::uint32_t atm0_start;
    std::uint32_t atm0_end;
    std::uint32_t atm1_color[3];
    std::uint32_t atm1_density;
    std::uint32_t atm1_start;
    std::uint32_t atm1_end;
    std::uint32_t sky_color[3];
    std::uint32_t sky_density;
    std::uint32_t pad_5c[17];
    std::uint32_t planar_color[3];
    std::uint32_t planar_density;
    std::uint32_t planar_start;
    std::uint32_t planar_end;
    std::uint32_t pad_b8[21];
    std::uint32_t planar_depth_factor;
    std::uint32_t planar_attenuation;
    std::uint32_t pad_114;
    std::uint32_t planar_transition;
};
static_assert(offsetof(FogEvalLayout, atm0_color) == 0x1cu);
static_assert(offsetof(FogEvalLayout, atm0_density) == 0x28u);
static_assert(offsetof(FogEvalLayout, atm0_start) == 0x2cu);
static_assert(offsetof(FogEvalLayout, atm0_end) == 0x30u);
static_assert(offsetof(FogEvalLayout, atm1_color) == 0x34u);
static_assert(offsetof(FogEvalLayout, atm1_density) == 0x40u);
static_assert(offsetof(FogEvalLayout, atm1_start) == 0x44u);
static_assert(offsetof(FogEvalLayout, atm1_end) == 0x48u);
static_assert(offsetof(FogEvalLayout, sky_density) == 0x58u);
static_assert(offsetof(FogEvalLayout, planar_color) == 0xa0u);
static_assert(offsetof(FogEvalLayout, planar_density) == 0xacu);
static_assert(offsetof(FogEvalLayout, planar_start) == 0xb0u);
static_assert(offsetof(FogEvalLayout, planar_end) == 0xb4u);
static_assert(offsetof(FogEvalLayout, planar_depth_factor) == 0x10cu);
static_assert(offsetof(FogEvalLayout, planar_attenuation) == 0x110u);
static_assert(offsetof(FogEvalLayout, planar_transition) == 0x118u);

namespace campaign_environment_classify_fog_mode {

enum class Access : unsigned {
    planar_density_r,
    planar_depth_r,
    one_const_r,
    planar_trans_r,
    atm0_density_eq_r,
    atm1_density_eq_r,
    planar_density_one_r,
    planar_start_cmp_r,
    planar_end_cmp_r,
    atm0_density_noplanar_r,
    atm1_density_noplanar_r,
    sky_density_noplanar_r,
    planar_end_sel_r,
    atm0_start_cmp_r,
    p0_col_x_r, p0_col_x_w,
    p0_col_y_r, p0_col_z_r, p0_col_y_w, p0_col_z_w,
    p0_dens_r, p0_dens_w,
    p0_atten_r, p0_atten_w,
    p0_start_r, p0_start_w,
    atm1_start_cmp_r,
    p1_col_x_r, p1_col_x_w,
    p1_col_y_r, p1_col_z_r, p1_col_y_w, p1_col_z_w,
    p1_dens_r, p1_dens_w,
    p1_atten_r, p1_atten_w,
    p1_start_r, p1_start_w,
    clear_planar_dens_w,
    clear_planar_depth_w,
    reset_planar_trans_w,
};

enum class Outcome : unsigned {
    none_active,
    atmospheric_only,
    sky_only,
    planar_direct,
    promoted_primary,
    promoted_secondary,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t fog = adapter.fog_ptr();
    const std::uint32_t pd = memory.load32(Access::planar_density_r, fog + offsetof(FogEvalLayout, planar_density));
    if (!adapter.init_zero_and_gt_zero(pd)) {
        const std::uint32_t a0 = memory.load32(Access::atm0_density_noplanar_r, fog + offsetof(FogEvalLayout, atm0_density));
        if (adapter.gt_zero(a0)) { adapter.finish_ret_const(1u, 0x1339b1u); return Outcome::atmospheric_only; }
        const std::uint32_t a1 = memory.load32(Access::atm1_density_noplanar_r, fog + offsetof(FogEvalLayout, atm1_density));
        if (adapter.gt_zero(a1)) { adapter.finish_ret_const(1u, 0x1339b1u); return Outcome::atmospheric_only; }
        const std::uint32_t sk = memory.load32(Access::sky_density_noplanar_r, fog + offsetof(FogEvalLayout, sky_density));
        if (adapter.gt_zero(sk)) { adapter.finish_ret_const(2u, 0x1339a8u); return Outcome::sky_only; }
        adapter.finish_ret_zero();
        return Outcome::none_active;
    }

    const std::uint32_t depth = memory.load32(Access::planar_depth_r, fog + offsetof(FogEvalLayout, planar_depth_factor));
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatConstAddr);
    if (!adapter.ucomiss_eq_one_and_edx3(depth, one)) {
        adapter.finish_ret_edx_unpushed();
        return Outcome::planar_direct;
    }
    const std::uint32_t trans = memory.load32(Access::planar_trans_r, fog + offsetof(FogEvalLayout, planar_transition));
    if (!adapter.ucomiss_eq_zero(trans)) {
        adapter.finish_ret_edx_unpushed();
        return Outcome::planar_direct;
    }

    const std::uint32_t a0 = memory.load32(Access::atm0_density_eq_r, fog + offsetof(FogEvalLayout, atm0_density));
    const bool a0_is_zero = adapter.ucomiss_eq_zero_and_push(a0);
    int promote = 0; // 0=none(3), 1=primary(4), 2=secondary(5)
    if (a0_is_zero) {
        promote = 1;
    } else {
        const std::uint32_t a1 = memory.load32(Access::atm1_density_eq_r, fog + offsetof(FogEvalLayout, atm1_density));
        if (adapter.ucomiss_eq_zero(a1)) {
            promote = 2;
        } else {
            const std::uint32_t pd2 = memory.load32(Access::planar_density_one_r, fog + offsetof(FogEvalLayout, planar_density));
            if (!adapter.ucomiss_eq_xmm2(pd2)) {
                adapter.finish_ret_edx_pushed();
                return Outcome::planar_direct;
            }
            const std::uint32_t ps = memory.load32(Access::planar_start_cmp_r, fog + offsetof(FogEvalLayout, planar_start));
            const std::uint32_t pe = memory.load32(Access::planar_end_cmp_r, fog + offsetof(FogEvalLayout, planar_end));
            if (!adapter.cmp_gt_xmm1(ps, pe)) {
                const std::uint32_t pe2 = memory.load32(Access::planar_end_sel_r, fog + offsetof(FogEvalLayout, planar_end));
                adapter.set_xmm1(pe2);
            }
            const std::uint32_t a0s = memory.load32(Access::atm0_start_cmp_r, fog + offsetof(FogEvalLayout, atm0_start));
            if (!adapter.cmp_lt_xmm3_xmm1(a0s)) {
                promote = 1;
            } else {
                const std::uint32_t a1s = memory.load32(Access::atm1_start_cmp_r, fog + offsetof(FogEvalLayout, atm1_start));
                if (!adapter.cmp_lt_xmm3_xmm1(a1s)) {
                    promote = 2;
                } else {
                    adapter.finish_ret_edx_pushed();
                    return Outcome::planar_direct;
                }
            }
        }
    }

    if (promote == 1) {
        const std::uint32_t src = adapter.set_edx_planar(fog);
        const std::uint32_t c0 = memory.load32(Access::p0_col_x_r, src + 0u);
        const std::uint32_t dst = adapter.set_esi_atm0(fog);
        memory.store32(Access::p0_col_x_w, dst + 0u, c0);
        const std::uint32_t c1 = memory.load32(Access::p0_col_y_r, src + 4u);
        const std::uint32_t c2 = memory.load32(Access::p0_col_z_r, src + 8u);
        memory.store32(Access::p0_col_y_w, dst + 4u, c1);
        memory.store32(Access::p0_col_z_w, dst + 8u, c2);
        const std::uint32_t d = memory.load32(Access::p0_dens_r, fog + offsetof(FogEvalLayout, planar_density));
        memory.store32(Access::p0_dens_w, fog + offsetof(FogEvalLayout, atm0_density), d);
        const std::uint32_t at = memory.load32(Access::p0_atten_r, fog + offsetof(FogEvalLayout, planar_attenuation));
        memory.store32(Access::p0_atten_w, fog + offsetof(FogEvalLayout, atm0_start), at);
        const std::uint32_t st = memory.load32(Access::p0_start_r, fog + offsetof(FogEvalLayout, planar_start));
        adapter.set_eax_const(4u);
        memory.store32(Access::p0_start_w, fog + offsetof(FogEvalLayout, atm0_end), st);
    } else {
        const std::uint32_t src = adapter.set_edx_planar(fog);
        const std::uint32_t c0 = memory.load32(Access::p1_col_x_r, src + 0u);
        const std::uint32_t dst = adapter.set_esi_atm1(fog);
        memory.store32(Access::p1_col_x_w, dst + 0u, c0);
        const std::uint32_t c1 = memory.load32(Access::p1_col_y_r, src + 4u);
        const std::uint32_t c2 = memory.load32(Access::p1_col_z_r, src + 8u);
        memory.store32(Access::p1_col_y_w, dst + 4u, c1);
        memory.store32(Access::p1_col_z_w, dst + 8u, c2);
        const std::uint32_t d = memory.load32(Access::p1_dens_r, fog + offsetof(FogEvalLayout, planar_density));
        memory.store32(Access::p1_dens_w, fog + offsetof(FogEvalLayout, atm1_density), d);
        const std::uint32_t at = memory.load32(Access::p1_atten_r, fog + offsetof(FogEvalLayout, planar_attenuation));
        memory.store32(Access::p1_atten_w, fog + offsetof(FogEvalLayout, atm1_start), at);
        const std::uint32_t st = memory.load32(Access::p1_start_r, fog + offsetof(FogEvalLayout, planar_start));
        adapter.set_eax_const(5u);
        memory.store32(Access::p1_start_w, fog + offsetof(FogEvalLayout, atm1_end), st);
    }

    adapter.pop_edi_before_reset();
    memory.store32(Access::clear_planar_dens_w, fog + offsetof(FogEvalLayout, planar_density), adapter.xmm0_bits());
    memory.store32(Access::clear_planar_depth_w, fog + offsetof(FogEvalLayout, planar_depth_factor), adapter.xmm0_bits());
    memory.store32(Access::reset_planar_trans_w, fog + offsetof(FogEvalLayout, planar_transition), adapter.xmm2_bits());
    adapter.finish_promoted();
    return promote == 1 ? Outcome::promoted_primary : Outcome::promoted_secondary;
}

} // namespace campaign_environment_classify_fog_mode
} // namespace halo2::native_campaign_environment_classify_fog_mode
