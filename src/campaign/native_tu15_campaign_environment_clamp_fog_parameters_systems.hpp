#pragma once
// Pure native domain logic for campaign environment fog parameter clamp/sanitize (132CD0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_clamp_fog_parameters {

inline constexpr std::uint32_t kMinEpsAddr = 0x46a0ecu;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kMaxClampThreshAddr = 0x46a188u;
inline constexpr std::uint32_t kDefaultColorPtrAddr = 0x474c34u;
inline constexpr std::uint32_t kPlanarTransScaleAddr = 0x46a1d8u;

struct FogSanitizeState {
    std::uint32_t pad_00[7];
    std::uint32_t atm0_col[3];
    std::uint32_t atm0_dens;
    std::uint32_t atm0_start;
    std::uint32_t atm0_end;
    std::uint32_t atm1_col[3];
    std::uint32_t atm1_dens;
    std::uint32_t atm1_start;
    std::uint32_t atm1_end;
    std::uint32_t sky_col[3];
    std::uint32_t sky_dens;
    std::uint32_t pad_5c[17];
    std::uint32_t planar_col[3];
    std::uint32_t planar_dens;
    std::uint32_t planar_start;
    std::uint32_t planar_end;
    std::uint32_t planar_trans_lo;
    std::uint32_t planar_trans_hi;
    std::uint8_t planar_use_override;
    std::uint8_t pad_c1[0x2fu];
    std::uint32_t override_mask;
};
static_assert(offsetof(FogSanitizeState, atm0_col) == 0x1cu);
static_assert(offsetof(FogSanitizeState, atm1_col) == 0x34u);
static_assert(offsetof(FogSanitizeState, sky_col) == 0x4cu);
static_assert(offsetof(FogSanitizeState, planar_col) == 0xa0u);
static_assert(offsetof(FogSanitizeState, planar_use_override) == 0xc0u);
static_assert(offsetof(FogSanitizeState, override_mask) == 0xf0u);

namespace campaign_environment_clamp_fog_parameters {

enum class Access : unsigned {
    override_mask_r,
    zero_atm0_w, zero_atm1_w, zero_planar_w,
    // Layer 0 (atm0)
    a0_dens_r, min_eps_r, one_r, max_thresh_r,
    a0_r_cmp_r, a0_r_rel1_r, a0_r_rel2_r,
    a0_g_cmp_r, a0_r_w, a0_g_rel1_r, a0_g_rel2_r,
    a0_b_cmp_r, a0_g_w, a0_b_rel1_r, a0_b_rel2_r,
    a0_b_w,
    a0_start_r, a0_end_cmp_r, a0_end_rel_r, a0_end_w,
    a0_dens_max_r, a0_dens_one_w, a0_dens_zero_w,
    a0_dens_eq_r, def_col_ptr_r,
    a0_def0_r, a0_def0_w, a0_def1_r, a0_def1_w, a0_def2_r, a0_def2_w, a0_start_zero_w, a0_end_zero_w,
    // Layer 1 (atm1)
    a1_dens_r,
    a1_r_cmp_r, a1_r_rel1_r, a1_r_rel2_r,
    a1_g_cmp_r, a1_r_w, a1_g_rel1_r, a1_g_rel2_r,
    a1_b_cmp_r, a1_g_w, a1_b_rel1_r, a1_b_rel2_r,
    a1_b_w,
    a1_start_r, a1_end_cmp_r, a1_end_rel_r, a1_end_w,
    a1_dens_max_r, a1_dens_one_w, a1_dens_zero_w,
    a1_dens_eq_r,
    a1_def0_r, a1_def0_w, a1_def1_r, a1_def1_w, a1_def2_r, a1_def2_w, a1_start_zero_w, a1_end_zero_w,
    // Layer 2 (planar)
    pl_dens_r,
    pl_r_cmp_r, pl_r_rel1_r, pl_r_rel2_r,
    pl_g_cmp_r, pl_r_w, pl_g_rel1_r, pl_g_rel2_r,
    pl_b_cmp_r, pl_g_w, pl_b_rel1_r, pl_b_rel2_r,
    pl_start_cmp_r, pl_b_w, pl_start_rel_r,
    pl_end_cmp_r, pl_start_w, pl_end_rel_r,
    pl_ov_flag_r, pl_end_w,
    pl_thi_cmp_r, pl_thi_rel_r, pl_thi_w, pl_scale_r, pl_tlo_w,
    pl_dens_max_r, pl_dens_one_w, pl_dens_zero_w,
    pl_dens_eq_r,
    pl_def0_r, pl_def0_w, pl_def1_r, pl_def1_w, pl_def2_r, pl_def2_w,
    pl_start_zero_w, pl_end_zero_w, pl_tlo_zero_w, pl_thi_zero_w,
    // Layer 3 (sky)
    sk_dens_r,
    sk_r_cmp_r, sk_r_rel1_r, sk_r_rel2_r,
    sk_g_cmp_r, sk_r_w, sk_g_rel1_r, sk_g_rel2_r,
    sk_b_cmp_r, sk_g_w, sk_b_rel1_r, sk_b_rel2_r,
    sk_b_w,
    sk_dens_max_r, sk_dens_one_w, sk_dens_zero_w,
    sk_dens_eq_r,
    sk_def0_r, sk_def0_w, sk_def1_r, sk_def1_w, sk_def2_r, sk_def2_w,
};

enum class Outcome : unsigned {
    all_inactive,
    partial_active,
    all_active,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t fog = adapter.fog_ptr();
    const std::uint32_t mask = memory.load32(Access::override_mask_r, fog + offsetof(FogSanitizeState, override_mask));
    adapter.zero_xmm0();
    if (adapter.mask_bit(mask, 1u)) memory.store32(Access::zero_atm0_w, fog + 0x28u, adapter.xmm0_bits());
    if (adapter.mask_bit(mask, 2u)) memory.store32(Access::zero_atm1_w, fog + 0x40u, adapter.xmm0_bits());
    if (adapter.mask_bit(mask, 4u)) memory.store32(Access::zero_planar_w, fog + 0xacu, adapter.xmm0_bits());

    unsigned active_count = 0u;
    auto clamp_rgb3 = [&](std::uint32_t base_off,
                          Access r_cmp, Access r_rel1, Access r_rel2,
                          Access g_cmp, Access r_w, Access g_rel1, Access g_rel2,
                          Access b_cmp, Access g_w, Access b_rel1, Access b_rel2) {
        auto do_one = [&](std::uint32_t off, Access cmp_a, Access rel1_a, Access rel2_a, bool has_prev_w, std::uint32_t prev_off, Access prev_w) {
            const std::uint32_t v = memory.load32(cmp_a, fog + off);
            adapter.cmp_xmm0_mem(v);
            if (has_prev_w) memory.store32(prev_w, fog + prev_off, adapter.xmm1_bits());
            if (!adapter.flags_le()) {
                adapter.set_xmm1_xmm0();
            } else {
                const std::uint32_t v1 = memory.load32(rel1_a, fog + off);
                if (!adapter.cmp_xmm1_gt_one(v1)) {
                    adapter.set_xmm1(memory.load32(rel2_a, fog + off));
                }
            }
        };
        do_one(base_off + 0u, r_cmp, r_rel1, r_rel2, false, 0u, r_w);
        do_one(base_off + 4u, g_cmp, g_rel1, g_rel2, true, base_off + 0u, r_w);
        do_one(base_off + 8u, b_cmp, b_rel1, b_rel2, true, base_off + 4u, g_w);
    };

    // --- Layer 0: atm0 ---
    const std::uint32_t a0d = memory.load32(Access::a0_dens_r, fog + 0x28u);
    const std::uint32_t eps = memory.load32(Access::min_eps_r, kMinEpsAddr);
    const std::uint32_t one = memory.load32(Access::one_r, kOneFloatAddr);
    const std::uint32_t mth = memory.load32(Access::max_thresh_r, kMaxClampThreshAddr);
    if (adapter.init_consts_and_gt_eps(a0d, eps, one, mth)) {
        ++active_count;
        clamp_rgb3(0x1cu, Access::a0_r_cmp_r, Access::a0_r_rel1_r, Access::a0_r_rel2_r,
                   Access::a0_g_cmp_r, Access::a0_r_w, Access::a0_g_rel1_r, Access::a0_g_rel2_r,
                   Access::a0_b_cmp_r, Access::a0_g_w, Access::a0_b_rel1_r, Access::a0_b_rel2_r);
        memory.store32(Access::a0_b_w, fog + 0x24u, adapter.xmm1_bits());
        const std::uint32_t st = memory.load32(Access::a0_start_r, fog + 0x2cu);
        const std::uint32_t en = memory.load32(Access::a0_end_cmp_r, fog + 0x30u);
        if (adapter.add_eps_and_cmp_lt_end(st, en)) {
            adapter.set_xmm1(memory.load32(Access::a0_end_rel_r, fog + 0x30u));
        }
        memory.store32(Access::a0_end_w, fog + 0x30u, adapter.xmm1_bits());
        const std::uint32_t dm = memory.load32(Access::a0_dens_max_r, fog + 0x28u);
        if (adapter.gt_max_thresh(dm)) memory.store32(Access::a0_dens_one_w, fog + 0x28u, adapter.xmm2_bits());
    } else {
        memory.store32(Access::a0_dens_zero_w, fog + 0x28u, adapter.xmm0_bits());
    }
    const std::uint32_t a0eq = memory.load32(Access::a0_dens_eq_r, fog + 0x28u);
    const std::uint32_t def_base = memory.load32(Access::def_col_ptr_r, kDefaultColorPtrAddr);
    if (adapter.ucomiss_eq_zero_and_push(a0eq)) {
        const std::uint32_t src = adapter.set_eax_def(def_base);
        const std::uint32_t d0 = memory.load32(Access::a0_def0_r, src + 0u);
        const std::uint32_t dst = adapter.set_esi_off(fog, 0x1cu);
        memory.store32(Access::a0_def0_w, dst + 0u, d0);
        const std::uint32_t d1 = memory.load32(Access::a0_def1_r, src + 4u);
        memory.store32(Access::a0_def1_w, dst + 4u, d1);
        const std::uint32_t d2 = memory.load32(Access::a0_def2_r, src + 8u);
        memory.store32(Access::a0_def2_w, dst + 8u, d2);
        memory.store32(Access::a0_start_zero_w, fog + 0x2cu, adapter.xmm0_bits());
        memory.store32(Access::a0_end_zero_w, fog + 0x30u, adapter.xmm0_bits());
    }

    // --- Layer 1: atm1 ---
    const std::uint32_t a1d = memory.load32(Access::a1_dens_r, fog + 0x40u);
    if (adapter.gt_eps(a1d)) {
        ++active_count;
        clamp_rgb3(0x34u, Access::a1_r_cmp_r, Access::a1_r_rel1_r, Access::a1_r_rel2_r,
                   Access::a1_g_cmp_r, Access::a1_r_w, Access::a1_g_rel1_r, Access::a1_g_rel2_r,
                   Access::a1_b_cmp_r, Access::a1_g_w, Access::a1_b_rel1_r, Access::a1_b_rel2_r);
        memory.store32(Access::a1_b_w, fog + 0x3cu, adapter.xmm1_bits());
        const std::uint32_t st = memory.load32(Access::a1_start_r, fog + 0x44u);
        const std::uint32_t en = memory.load32(Access::a1_end_cmp_r, fog + 0x48u);
        if (adapter.add_eps_and_cmp_lt_end(st, en)) {
            adapter.set_xmm1(memory.load32(Access::a1_end_rel_r, fog + 0x48u));
        }
        memory.store32(Access::a1_end_w, fog + 0x48u, adapter.xmm1_bits());
        const std::uint32_t dm = memory.load32(Access::a1_dens_max_r, fog + 0x40u);
        if (adapter.gt_max_thresh(dm)) memory.store32(Access::a1_dens_one_w, fog + 0x40u, adapter.xmm2_bits());
    } else {
        memory.store32(Access::a1_dens_zero_w, fog + 0x40u, adapter.xmm0_bits());
    }
    const std::uint32_t a1eq = memory.load32(Access::a1_dens_eq_r, fog + 0x40u);
    if (adapter.ucomiss_eq_zero(a1eq)) {
        const std::uint32_t src = adapter.set_eax_def(def_base);
        const std::uint32_t d0 = memory.load32(Access::a1_def0_r, src + 0u);
        const std::uint32_t dst = adapter.set_esi_off(fog, 0x34u);
        memory.store32(Access::a1_def0_w, dst + 0u, d0);
        const std::uint32_t d1 = memory.load32(Access::a1_def1_r, src + 4u);
        memory.store32(Access::a1_def1_w, dst + 4u, d1);
        const std::uint32_t d2 = memory.load32(Access::a1_def2_r, src + 8u);
        memory.store32(Access::a1_def2_w, dst + 8u, d2);
        memory.store32(Access::a1_start_zero_w, fog + 0x44u, adapter.xmm0_bits());
        memory.store32(Access::a1_end_zero_w, fog + 0x48u, adapter.xmm0_bits());
    }

    // --- Layer 2: planar ---
    const std::uint32_t pld = memory.load32(Access::pl_dens_r, fog + 0xacu);
    if (adapter.gt_eps(pld)) {
        ++active_count;
        clamp_rgb3(0xa0u, Access::pl_r_cmp_r, Access::pl_r_rel1_r, Access::pl_r_rel2_r,
                   Access::pl_g_cmp_r, Access::pl_r_w, Access::pl_g_rel1_r, Access::pl_g_rel2_r,
                   Access::pl_b_cmp_r, Access::pl_g_w, Access::pl_b_rel1_r, Access::pl_b_rel2_r);
        // L132f4c: cmp eps vs planar_start ([0xb0]), store planar_b ([0xa8])
        const std::uint32_t pst = memory.load32(Access::pl_start_cmp_r, fog + 0xb0u);
        adapter.cmp_xmm3_mem(pst);
        memory.store32(Access::pl_b_w, fog + 0xa8u, adapter.xmm1_bits());
        if (adapter.set_xmm1_xmm3_and_check_le()) {
            adapter.set_xmm1(memory.load32(Access::pl_start_rel_r, fog + 0xb0u));
        }
        // L132f68: cmp eps vs planar_end ([0xb4]), store planar_start ([0xb0])
        const std::uint32_t pen = memory.load32(Access::pl_end_cmp_r, fog + 0xb4u);
        adapter.cmp_xmm3_mem(pen);
        memory.store32(Access::pl_start_w, fog + 0xb0u, adapter.xmm1_bits());
        if (adapter.set_xmm1_xmm3_and_check_le()) {
            adapter.set_xmm1(memory.load32(Access::pl_end_rel_r, fog + 0xb4u));
        }
        // L132f84: read planar_use_override ([0xc0]), store planar_end ([0xb4])
        const std::uint8_t ov = memory.load8(Access::pl_ov_flag_r, fog + 0xc0u);
        const bool ov_zero = adapter.is_zero_u8_al(ov);
        memory.store32(Access::pl_end_w, fog + 0xb4u, adapter.xmm1_bits());
        if (ov_zero) {
            const std::uint32_t thi = memory.load32(Access::pl_thi_cmp_r, fog + 0xbcu);
            adapter.cmp_xmm3_mem(thi);
            if (adapter.set_xmm1_xmm3_and_check_le()) {
                adapter.set_xmm1(memory.load32(Access::pl_thi_rel_r, fog + 0xbcu));
            }
            memory.store32(Access::pl_thi_w, fog + 0xbcu, adapter.xmm1_bits());
            const std::uint32_t sc = memory.load32(Access::pl_scale_r, kPlanarTransScaleAddr);
            adapter.mul_xmm1_bits(sc);
            memory.store32(Access::pl_tlo_w, fog + 0xb8u, adapter.xmm1_bits());
        }
        const std::uint32_t dm = memory.load32(Access::pl_dens_max_r, fog + 0xacu);
        if (adapter.gt_max_thresh(dm)) memory.store32(Access::pl_dens_one_w, fog + 0xacu, adapter.xmm2_bits());
    } else {
        memory.store32(Access::pl_dens_zero_w, fog + 0xacu, adapter.xmm0_bits());
    }
    const std::uint32_t pleq = memory.load32(Access::pl_dens_eq_r, fog + 0xacu);
    if (adapter.ucomiss_eq_zero(pleq)) {
        const std::uint32_t src = adapter.set_eax_def(def_base);
        const std::uint32_t d0 = memory.load32(Access::pl_def0_r, src + 0u);
        const std::uint32_t dst = adapter.set_esi_off(fog, 0xa0u);
        memory.store32(Access::pl_def0_w, dst + 0u, d0);
        const std::uint32_t d1 = memory.load32(Access::pl_def1_r, src + 4u);
        memory.store32(Access::pl_def1_w, dst + 4u, d1);
        const std::uint32_t d2 = memory.load32(Access::pl_def2_r, src + 8u);
        memory.store32(Access::pl_def2_w, dst + 8u, d2);
        memory.store32(Access::pl_start_zero_w, fog + 0xb0u, adapter.xmm0_bits());
        memory.store32(Access::pl_end_zero_w, fog + 0xb4u, adapter.xmm0_bits());
        memory.store32(Access::pl_tlo_zero_w, fog + 0xb8u, adapter.xmm0_bits());
        memory.store32(Access::pl_thi_zero_w, fog + 0xbcu, adapter.xmm0_bits());
    }

    // --- Layer 3: sky ---
    const std::uint32_t skd = memory.load32(Access::sk_dens_r, fog + 0x58u);
    if (adapter.gt_eps_and_pop_saved(skd)) {
        ++active_count;
        clamp_rgb3(0x4cu, Access::sk_r_cmp_r, Access::sk_r_rel1_r, Access::sk_r_rel2_r,
                   Access::sk_g_cmp_r, Access::sk_r_w, Access::sk_g_rel1_r, Access::sk_g_rel2_r,
                   Access::sk_b_cmp_r, Access::sk_g_w, Access::sk_b_rel1_r, Access::sk_b_rel2_r);
        memory.store32(Access::sk_b_w, fog + 0x54u, adapter.xmm1_bits());
        const std::uint32_t dm = memory.load32(Access::sk_dens_max_r, fog + 0x58u);
        if (adapter.gt_max_thresh(dm)) memory.store32(Access::sk_dens_one_w, fog + 0x58u, adapter.xmm2_bits());
    } else {
        memory.store32(Access::sk_dens_zero_w, fog + 0x58u, adapter.xmm0_bits());
    }
    const std::uint32_t skeq = memory.load32(Access::sk_dens_eq_r, fog + 0x58u);
    if (adapter.ucomiss_eq_zero(skeq)) {
        const std::uint32_t src = adapter.advance_edx_def();
        const std::uint32_t d0 = memory.load32(Access::sk_def0_r, src + 0u);
        const std::uint32_t dst = adapter.advance_ecx_sky();
        memory.store32(Access::sk_def0_w, dst + 0u, d0);
        const std::uint32_t d1 = memory.load32(Access::sk_def1_r, src + 4u);
        memory.store32(Access::sk_def1_w, dst + 4u, d1);
        const std::uint32_t d2 = memory.load32(Access::sk_def2_r, src + 8u);
        memory.store32(Access::sk_def2_w, dst + 8u, d2);
    }

    adapter.finish();
    if (active_count == 0u) return Outcome::all_inactive;
    if (active_count == 4u) return Outcome::all_active;
    return Outcome::partial_active;
}

} // namespace campaign_environment_clamp_fog_parameters
} // namespace halo2::native_campaign_environment_clamp_fog_parameters
