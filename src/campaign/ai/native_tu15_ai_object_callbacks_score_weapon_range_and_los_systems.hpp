#pragma once
// Pure native domain logic for AI firing-position weapon range and threat LOS scoring (268BB0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_weapon_range_and_los {

inline constexpr std::uint32_t kObjectTablePtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kActorTablePtrAddr = 0x5020c8u;
inline constexpr std::uint32_t kRangeScaleFactorAddr = 0x456910u;
inline constexpr std::uint32_t kRangeWeightAddr = 0x46a110u;
inline constexpr std::uint32_t kRangeSlopeMaxAddr = 0x46a11cu;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kSectorBonusAddr = 0x46a118u;
inline constexpr std::uint32_t kMaxRayDistSqInitAddr = 0x45695cu;
inline constexpr std::uint32_t kMaxRayDistSqCapAddr = 0x46a6ecu;
inline constexpr std::uint32_t kRayPenaltyMaxAddr = 0x46a10cu;
inline constexpr std::uint32_t kRayPenaltyScaleAddr = 0x46a130u;

inline constexpr std::uint32_t kGetPrimaryWeaponTarget = 0x1ea1d0u;
inline constexpr std::uint32_t kGetWeaponRangeInfoTarget = 0x1ed530u;
inline constexpr std::uint32_t kInitUnitIterTarget = 0xd2b60u;
inline constexpr std::uint32_t kNextUnitIterTarget = 0xd2bd0u;
inline constexpr std::uint32_t kFindActiveWeaponTarget = 0xe77d0u;
inline constexpr std::uint32_t kGetCombatStatusTarget = 0x27c710u;

struct WeaponRangeInfo {
    std::uint32_t pad_00[3];
    std::uint32_t max_range;
    std::uint32_t pad_10;
    std::uint32_t min_range_default;
    std::uint32_t opt_range_default;
    std::uint32_t pad_1c[2];
    std::uint32_t min_range_mode1;
    std::uint32_t opt_range_mode1;
    std::uint32_t min_range_mode2;
    std::uint32_t opt_range_mode2;
};
static_assert(offsetof(WeaponRangeInfo, max_range) == 0xcu);
static_assert(offsetof(WeaponRangeInfo, min_range_default) == 0x14u);
static_assert(offsetof(WeaponRangeInfo, opt_range_default) == 0x18u);
static_assert(offsetof(WeaponRangeInfo, min_range_mode1) == 0x24u);
static_assert(offsetof(WeaponRangeInfo, opt_range_mode1) == 0x28u);
static_assert(offsetof(WeaponRangeInfo, min_range_mode2) == 0x2cu);
static_assert(offsetof(WeaponRangeInfo, opt_range_mode2) == 0x30u);

namespace ai_object_callbacks_score_weapon_range_and_los {

enum class Access : unsigned {
    arg_actor_r,
    obj_tbl_r,
    prim_obj_data_r, prim_obj_ptr_r, prim_obj_tag_r,
    best_info_init_w,
    actor_tbl_r, actor_data_r, actor_group_r,
    iter_handle_r, iter_obj_data_r, iter_obj_ptr_r, iter_obj_flag_r,
    wep_obj_data_r, iter_obj_parent_r, wep_obj_ptr_r, wep_obj_tag_r,
    cur_best_r, cur_best_max_r, cand_max_r, best_info_update_w,
    final_best_r,
    opt_def_r, local_opt_def_w, min_def_r, local_min_def_w,
    combat_override_r, combat_mode_r,
    opt_m2_r, local_opt_m2_w, min_m2_r,
    opt_m1_r, local_opt_m1_w, min_m1_r,
    local_min_override_w,
    arg_count_r, arg_arr_r, arg_ctx_r, local_opt_r, local_min_r,
    // loop
    item_active_r, ctx_use_range_r,
    item_dist_sq_r, info_max_r, dist_spill_w, dist_reload_r,
    range_scale_r, range_weight_cap_r, range_weight_mul_r,
    score_r1_r, score_r1_w,
    ctx_min_override_1_r, ctx_min_override_2_r, local_min_clamped_w, local_min_reload_r,
    slope_max_r, slope_weight_cap_r, half_const_r, slope_weight_mul_r,
    score_r2_r, score_r2_w,
    item_obj_r, item_obj_sector_r, ctx_pref_sector_r,
    score_sec_r, sector_bonus_r, score_sec_w,
    ctx_has_rays_r, ctx_ray_cnt_r, max_ray_init_r, local_min_sq_init_w,
    ray_type_r,
    pos_x_r, pos_z_r, ray_ox_r, ray_oz_r, ray_dz_r, ray_dx_r, pos_y_r, ray_oy_r, ray_dy_r,
    ray_dx2_r, ray_dz2_r, ray_dy2_r,
    reload_opt_after_rays_r, reload_min_after_rays_r, local_min_sq_w,
    ray_cap_r, ray_pen_max_r, local_min_sq_fp_r, ray_pen_scale_r, ray_pen_spill_w, ray_pen_reload_r,
    score_ray_r, score_ray_w,
};

enum class Outcome : unsigned {
    no_weapon_info,
    empty_positions,
    scored_positions,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_prologue();
    const std::uint32_t actor_h = memory.load32(Access::arg_actor_r, adapter.esp_off(0x28u));
    const std::uint32_t prim_wep = adapter.call_get_primary_weapon(actor_h);
    const std::uint32_t otbl = memory.load32(Access::obj_tbl_r, kObjectTablePtrAddr);
    std::uint32_t best = 0u;
    if (adapter.cmp_neq_neg1(prim_wep)) {
        const std::uint32_t odata = memory.load32(Access::prim_obj_data_r, otbl + 0x44u);
        const std::uint32_t off = adapter.obj_slot_off(prim_wep);
        const std::uint32_t optr = memory.load32(Access::prim_obj_ptr_r, odata + off + 8u);
        const std::uint32_t tag = memory.load32(Access::prim_obj_tag_r, optr + 0u);
        best = adapter.call_get_weapon_info_primary(tag);
    }

    const bool has_best = adapter.test_and_save_best(best);
    memory.store32(Access::best_info_init_w, adapter.esp_off(0x30u), best);
    if (!has_best) {
        const std::uint32_t atbl = memory.load32(Access::actor_tbl_r, kActorTablePtrAddr);
        const std::uint32_t adata = memory.load32(Access::actor_data_r, atbl + 0x44u);
        const std::uint32_t aptr = adapter.calc_actor_ptr(adata, actor_h);
        const std::uint32_t grp = memory.load32(Access::actor_group_r, aptr + 0x26cu);
        if (!adapter.cmp_neq_neg1(grp)) {
            adapter.finish();
            return Outcome::no_weapon_info;
        }
        if (!adapter.call_init_and_first_iter()) {
            adapter.finish();
            return Outcome::no_weapon_info;
        }
        do {
            const std::uint32_t uh = memory.load32(Access::iter_handle_r, adapter.esp_off(0x24u));
            const std::uint32_t off = adapter.obj_slot_off_iter(uh);
            const std::uint32_t odata = memory.load32(Access::iter_obj_data_r, otbl + 0x44u);
            const std::uint32_t uptr = memory.load32(Access::iter_obj_ptr_r, odata + off + 8u);
            const std::uint8_t ufl = memory.load8(Access::iter_obj_flag_r, uptr + 0xaau);
            if (!adapter.test_u8_nz(ufl)) {
                const std::uint32_t wh = adapter.call_find_active_weapon();
                if (adapter.cmp_neq_neg1(wh)) {
                    const std::uint32_t wdata = memory.load32(Access::wep_obj_data_r, otbl + 0x44u);
                    const std::uint32_t parent = memory.load32(Access::iter_obj_parent_r, uptr + 0x12cu);
                    const std::uint32_t woff = adapter.wep_slot_off(wh);
                    const std::uint32_t wptr = memory.load32(Access::wep_obj_ptr_r, wdata + woff + 8u);
                    const std::uint32_t wtag = memory.load32(Access::wep_obj_tag_r, wptr + 0u);
                    const std::uint32_t cand = adapter.call_get_weapon_info_iter(parent, wtag);
                    if (adapter.test_eax_nz(cand)) {
                        const std::uint32_t cur = memory.load32(Access::cur_best_r, adapter.esp_off(0x30u));
                        bool take = !adapter.test_ecx_nz(cur);
                        if (!take) {
                            const std::uint32_t cmax = memory.load32(Access::cur_best_max_r, cur + 0xcu);
                            const std::uint32_t nmax = memory.load32(Access::cand_max_r, cand + 0xcu);
                            take = adapter.f32_gt(cmax, nmax);
                        }
                        if (take) memory.store32(Access::best_info_update_w, adapter.esp_off(0x30u), cand);
                    }
                }
            }
        } while (adapter.call_next_iter());

        const std::uint32_t fb = memory.load32(Access::final_best_r, adapter.esp_off(0x30u));
        if (!adapter.test_eax_nz(fb)) {
            adapter.finish();
            return Outcome::no_weapon_info;
        }
        best = adapter.set_ebx_best(fb);
    }

    const std::uint32_t cstatus = adapter.call_get_combat_status();
    const bool has_cstatus = adapter.test_eax_nz(cstatus);
    const std::uint32_t opt_d = memory.load32(Access::opt_def_r, best + offsetof(WeaponRangeInfo, opt_range_default));
    adapter.load_xmm0(opt_d);
    memory.store32(Access::local_opt_def_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
    const std::uint32_t min_d = memory.load32(Access::min_def_r, best + offsetof(WeaponRangeInfo, min_range_default));
    adapter.load_xmm0(min_d);
    memory.store32(Access::local_min_def_w, adapter.esp_off(0x30u), adapter.xmm0_bits());

    if (has_cstatus) {
        const std::uint8_t ov = memory.load8(Access::combat_override_r, cstatus + 0x31u);
        if (adapter.i8_gt_zero(ov)) {
            adapter.sext_i8_dec(ov);
        } else {
            memory.load16(Access::combat_mode_r, cstatus + 0x24u);
        }
        const int mode_sel = adapter.select_combat_mode();
        if (mode_sel == 1) {
            const std::uint32_t om1 = memory.load32(Access::opt_m1_r, best + offsetof(WeaponRangeInfo, opt_range_mode1));
            adapter.load_xmm0(om1);
            memory.store32(Access::local_opt_m1_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
            const std::uint32_t mm1 = memory.load32(Access::min_m1_r, best + offsetof(WeaponRangeInfo, min_range_mode1));
            adapter.load_xmm0(mm1);
            memory.store32(Access::local_min_override_w, adapter.esp_off(0x30u), adapter.xmm0_bits());
        } else if (mode_sel == 2) {
            const std::uint32_t om2 = memory.load32(Access::opt_m2_r, best + offsetof(WeaponRangeInfo, opt_range_mode2));
            adapter.load_xmm0(om2);
            memory.store32(Access::local_opt_m2_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
            const std::uint32_t mm2 = memory.load32(Access::min_m2_r, best + offsetof(WeaponRangeInfo, min_range_mode2));
            adapter.load_xmm0(mm2);
            memory.store32(Access::local_min_override_w, adapter.esp_off(0x30u), adapter.xmm0_bits());
        }
    }

    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0x38u));
    if (adapter.count_le_zero(cnt)) {
        adapter.finish();
        return Outcome::empty_positions;
    }

    const std::uint32_t arr0 = memory.load32(Access::arg_arr_r, adapter.esp_off(0x3cu));
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(0x34u));
    const std::uint32_t opt_v = memory.load32(Access::local_opt_r, adapter.esp_off(0x10u));
    const std::uint32_t min_v = memory.load32(Access::local_min_r, adapter.esp_off(0x30u));
    std::uint32_t item = adapter.init_pos_loop(arr0, ctx, opt_v, min_v, cnt);

    for (;;) {
        const std::uint8_t act = memory.load8(Access::item_active_r, item - 8u);
        if (adapter.test_u8_nz(act)) {
            const std::uint8_t ur = memory.load8(Access::ctx_use_range_r, ctx + 0x618u);
            if (adapter.test_u8_nz(ur)) {
                const std::uint32_t dsq = memory.load32(Access::item_dist_sq_r, item - 0x24u);
                const std::uint32_t imax = memory.load32(Access::info_max_r, best + 0xcu);
                const bool max_gt_zero = adapter.fp_sqrt_and_cmp_max(dsq, imax);
                const std::uint32_t dspill = adapter.fp_spill_pop();
                memory.store32(Access::dist_spill_w, adapter.esp_off(0x3cu), dspill);
                const std::uint32_t dist_v = memory.load32(Access::dist_reload_r, adapter.esp_off(0x3cu));
                adapter.load_xmm1(dist_v);

                if (max_gt_zero) {
                    const std::uint32_t rsc = memory.load32(Access::range_scale_r, kRangeScaleFactorAddr);
                    if (adapter.scaled_max_gt_dist(rsc)) {
                        const std::uint32_t rw = memory.load32(Access::range_weight_cap_r, kRangeWeightAddr);
                        adapter.load_xmm0(rw);
                    } else {
                        const std::uint32_t rw = memory.load32(Access::range_weight_mul_r, kRangeWeightAddr);
                        adapter.div_and_mul_range_weight(rw);
                    }
                    const std::uint32_t s1 = memory.load32(Access::score_r1_r, item + 0u);
                    memory.store32(Access::score_r1_w, item + 0u, adapter.add_xmm0_to_xmm4(s1));
                }

                if (adapter.opt_gt_zero_and_gt_dist()) {
                    const std::uint32_t cmin1 = memory.load32(Access::ctx_min_override_1_r, ctx + 0x678u);
                    if (adapter.min_le_ctx_min(cmin1)) {
                        const std::uint32_t cmin2 = memory.load32(Access::ctx_min_override_2_r, ctx + 0x678u);
                        adapter.load_xmm0(cmin2);
                        memory.store32(Access::local_min_clamped_w, adapter.esp_off(0x30u), adapter.xmm0_bits());
                    }
                    const std::uint32_t lmin = memory.load32(Access::local_min_reload_r, adapter.esp_off(0x30u));
                    adapter.compute_opt_margin(lmin);
                    const std::uint32_t smax = memory.load32(Access::slope_max_r, kRangeSlopeMaxAddr);
                    if (adapter.margin_gt_slope_max(smax)) {
                        const std::uint32_t rw = memory.load32(Access::slope_weight_cap_r, kRangeWeightAddr);
                        adapter.load_xmm1(rw);
                    } else if (adapter.margin_gt_zero()) {
                        const std::uint32_t hc = memory.load32(Access::half_const_r, kHalfFloatAddr);
                        const std::uint32_t rw = memory.load32(Access::slope_weight_mul_r, kRangeWeightAddr);
                        adapter.scale_margin_bonus(hc, rw);
                    }
                    const std::uint32_t s2 = memory.load32(Access::score_r2_r, item + 0u);
                    memory.store32(Access::score_r2_w, item + 0u, adapter.add_xmm1_to_xmm0(s2));
                }

                const std::uint32_t iobj = memory.load32(Access::item_obj_r, item - 0x54u);
                const std::uint16_t isec = memory.load16(Access::item_obj_sector_r, iobj + 0xcu);
                const std::uint16_t psec = memory.load16(Access::ctx_pref_sector_r, ctx + 0x65cu);
                if (adapter.cmp_u16_eq(isec, psec)) {
                    const std::uint32_t ss = memory.load32(Access::score_sec_r, item + 0u);
                    const std::uint32_t sb = memory.load32(Access::sector_bonus_r, kSectorBonusAddr);
                    memory.store32(Access::score_sec_w, item + 0u, adapter.add_f32_xmm0(ss, sb));
                }
            }

            const std::uint16_t hr = memory.load16(Access::ctx_has_rays_r, ctx + 0x278u);
            if (adapter.i16_gt_zero(hr)) {
                const std::uint16_t rcnt = memory.load16(Access::ctx_ray_cnt_r, ctx + 0x274u);
                const std::uint32_t mri = memory.load32(Access::max_ray_init_r, kMaxRayDistSqInitAddr);
                const bool has_rcnt = adapter.prep_ray_loop(rcnt, mri);
                memory.store32(Access::local_min_sq_init_w, adapter.esp_off(0x38u), adapter.xmm6_bits());
                if (has_rcnt) {
                    std::uint32_t rptr = adapter.init_ray_iter(ctx, rcnt);
                    for (;;) {
                        const std::uint16_t rty = memory.load16(Access::ray_type_r, rptr - 0x14u);
                        if (adapter.cmp_rty_eq_ebp(rty)) {
                            const std::uint32_t px = memory.load32(Access::pos_x_r, item - 0x48u);
                            const std::uint32_t pz = memory.load32(Access::pos_z_r, item - 0x40u);
                            const std::uint32_t rox = memory.load32(Access::ray_ox_r, rptr - 0x10u);
                            const std::uint32_t roz = memory.load32(Access::ray_oz_r, rptr - 0x8u);
                            const std::uint32_t rdz = memory.load32(Access::ray_dz_r, rptr + 0x4u);
                            const std::uint32_t rdx = memory.load32(Access::ray_dx_r, rptr - 0x4u);
                            const std::uint32_t py = memory.load32(Access::pos_y_r, item - 0x44u);
                            const std::uint32_t roy = memory.load32(Access::ray_oy_r, rptr - 0xcu);
                            const std::uint32_t rdy = memory.load32(Access::ray_dy_r, rptr + 0x0u);
                            if (adapter.ray_proj_gt_zero(px, pz, rox, roz, rdz, rdx, py, roy, rdy)) {
                                const std::uint32_t rdx2 = memory.load32(Access::ray_dx2_r, rptr - 0x4u);
                                const std::uint32_t rdz2 = memory.load32(Access::ray_dz2_r, rptr + 0x4u);
                                const std::uint32_t rdy2 = memory.load32(Access::ray_dy2_r, rptr + 0x0u);
                                adapter.update_min_ray_dist_sq(rdx2, rdz2, rdy2);
                            }
                        }
                        rptr = adapter.advance_ray_iter();
                        if (adapter.loop_done()) break;
                    }
                    const std::uint32_t ro = memory.load32(Access::reload_opt_after_rays_r, adapter.esp_off(0x10u));
                    const std::uint32_t rm = memory.load32(Access::reload_min_after_rays_r, adapter.esp_off(0x30u));
                    adapter.restore_opt_min(ro, rm);
                    memory.store32(Access::local_min_sq_w, adapter.esp_off(0x38u), adapter.xmm6_bits());
                }

                const std::uint32_t rcap = memory.load32(Access::ray_cap_r, kMaxRayDistSqCapAddr);
                const std::uint32_t rpmax = memory.load32(Access::ray_pen_max_r, kRayPenaltyMaxAddr);
                if (adapter.ray_min_sq_lt_cap(rcap, rpmax)) {
                    const std::uint32_t msq = memory.load32(Access::local_min_sq_fp_r, adapter.esp_off(0x38u));
                    const std::uint32_t rps = memory.load32(Access::ray_pen_scale_r, kRayPenaltyScaleAddr);
                    const std::uint32_t sp = adapter.fp_sqrt_mul_pop(msq, rps);
                    memory.store32(Access::ray_pen_spill_w, adapter.esp_off(0x3cu), sp);
                    const std::uint32_t rp = memory.load32(Access::ray_pen_reload_r, adapter.esp_off(0x3cu));
                    adapter.load_xmm0(rp);
                }
                const std::uint32_t sray = memory.load32(Access::score_ray_r, item + 0u);
                memory.store32(Access::score_ray_w, item + 0u, adapter.add_xmm0_to_xmm1(sray));
            }
        }

        item = adapter.advance_pos_loop();
        if (adapter.loop_done()) break;
    }

    adapter.finish();
    return Outcome::scored_positions;
}

} // namespace ai_object_callbacks_score_weapon_range_and_los
} // namespace halo2::native_ai_object_callbacks_score_weapon_range_and_los
