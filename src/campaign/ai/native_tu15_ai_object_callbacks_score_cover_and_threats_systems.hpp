#pragma once
// Pure native domain logic for AI cover threat arc and target range scoring (268FA0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_cover_and_threats {

inline constexpr std::uint32_t kActorTablePtrAddr = 0x5020c8u;
inline constexpr std::uint32_t kPropTablePtrAddr = 0x52be7cu;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kObjectTablePtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kBaseThreatWeightAddr = 0x46a124u;
inline constexpr std::uint32_t kRangeLimitScaleAddr = 0x449fd4u;
inline constexpr std::uint32_t kRangeFactorAddr = 0x46a11cu;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kMinWeightAddr = 0x46a120u;
inline constexpr std::uint32_t kEpsWeightAddr = 0x46a0e8u;
inline constexpr std::uint32_t kMaxThreatDistAddr = 0x45695cu;
inline constexpr std::uint32_t kTier1BonusAddr = 0x46a6e8u;
inline constexpr std::uint32_t kTierDefaultBonusAddr = 0x46a110u;
inline constexpr std::uint32_t kSecTier1BonusAddr = 0x46a0e4u;
inline constexpr std::uint32_t kSecTierDefaultBonusAddr = 0x46a10cu;
inline constexpr std::uint32_t kProxDistMaxAddr = 0x46a108u;
inline constexpr std::uint32_t kProxLerpScaleAddr = 0x46a200u;

inline constexpr std::uint32_t kGetWeaponInfoTarget = 0x1ed4f0u;
inline constexpr std::uint32_t kCheckPropVisTarget = 0x1e7810u;
inline constexpr std::uint32_t kGetUnitBoundsTarget = 0x1b92d0u;
inline constexpr std::uint32_t kGetObjCenterTarget = 0xbbe00u;
inline constexpr std::uint32_t kClassifyArcTarget = 0x271790u;

struct ActorCoverHeader {
    std::uint32_t pad_00[9];
    std::uint16_t team_index;
    std::uint16_t pad_26;
    std::uint32_t pad_28[2];
    std::uint32_t target_prop_handle;
    std::uint32_t pad_34[8];
    std::uint32_t character_tag_handle;
};
static_assert(offsetof(ActorCoverHeader, team_index) == 0x24u);
static_assert(offsetof(ActorCoverHeader, target_prop_handle) == 0x30u);
static_assert(offsetof(ActorCoverHeader, character_tag_handle) == 0x54u);

namespace ai_object_callbacks_score_cover_and_threats {

enum class Access : unsigned {
    actor_tbl_r, actor_data_r, arg_actor_h_r, arg_ctx_r, local_actor_w,
    ctx_skip_flag_r, local_had_tgt_init_w,
    ctx_use_wep_r, c_base_wt_r, arg_count_r,
    wep_range1_r, c_range_lim_r, ctx_cur_dist_r,
    wep_range2_r, wep_range3_r, wep_range4_r, c_range_fac_r, c_one_wep_r,
    c_min_wt_cmp_r, c_min_wt_set_r, c_eps_wt_r,
    // section 1 loop
    s1_arg_arr_r, s1_one_r, s1_item_act_r, s1_ctx_ideal_r, s1_item_d1_r, s1_item_d2_r, s1_score_r, s1_score_w,
    // section 2 (target prop)
    s2_actor_r, s2_prop_h_r, s2_prop_tbl_r, s2_prop_data_r, s2_squad_idx_r,
    s2_scen_r, s2_squads_r, s2_squad_flags_r, s2_squad_extra_r,
    s2_prop_obj_r, s2_obj_tbl_r, s2_obj_data_r, s2_obj_ptr_r, s2_obj_team_r,
    s2_actor2_r, s2_actor_team_r, s2_prop_obj2_r,
    s2_rad_max_r, s2_rad_max_w, s2_rad_min_r, s2_rad_min_w,
    s2_arg_arr_r, s2_r_max_load_r, s2_r_min_load_r,
    s2_item_act_r, s2_px_r, s2_base_wt_r, s2_tx_r, s2_py_r, s2_ty_r, s2_pz_r, s2_tz_r,
    s2_dist_spill_w, s2_r_max_fp_r, s2_dist_reload_r, s2_one_r, s2_score_r, s2_score_w,
    s2_had_tgt_w, s2_reload_ctx_r,
    // section 3 (threats)
    s3_has_threats_r, s3_arg_arr_r, s3_item_ptr_init_w, s3_loop_cnt_init_w,
    s3_item_act_r, s3_t1_init_w, s3_t0_init_w, s3_t2_init_w,
    s3_thr_cnt_init_r, s3_max_dist_init_r, s3_min_dist_init_w,
    s3_thr_type_r, s3_thr_dist_init_w,
    s3_arc_dist_r, s3_min_dist_cmp_r, s3_min_dist_upd_w,
    s3_thr_type2_r, s3_t0_cmp_r, s3_t0_upd_w, s3_t1_cmp_r, s3_t1_upd_w,
    s3_ctx_sec_r, s3_ctx_sec_en_r, s3_t2_cmp_r, s3_t2_upd_w,
    s3_min_dist_rel_r, s3_ctx_rel_r, s3_item_rel_r, s3_thr_cnt_cmp_r,
    s3_t1_final_r, s3_t1_bon_r, s3_t0_final_r, s3_t0_bon2_r, s3_t0_bon1_r, s3_t_def_bon_r,
    s3_t2_final_r, s3_score1_r, s3_score1_w,
    s3_t2_bon1_r, s3_t2_bon0_r,
    s3_had_tgt_r, s3_score2_w,
    s3_actor3_r, s3_char_tag_r,
    s3_tag_tbl_r, s3_tag_ptr_r, s3_char_cnt_r, s3_char_parent_r,
    s3_char_blk_r, s3_char_flags_r,
    s3_prox_max_r, s3_prox_min_r, s3_prox_wt_r, s3_prox_one_r, s3_prox_scale_r, s3_score3_w,
    s3_loop_cnt_r, s3_item_ptr_upd_w, s3_loop_cnt_upd_w,
};

enum class Outcome : unsigned {
    skipped_flag,
    evaluated_no_threats,
    evaluated_with_threats,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_prologue();
    const std::uint32_t atbl = memory.load32(Access::actor_tbl_r, kActorTablePtrAddr);
    const std::uint32_t adata = memory.load32(Access::actor_data_r, atbl + 0x44u);
    adapter.push_ebx();
    const std::uint32_t ah = memory.load32(Access::arg_actor_h_r, adapter.esp_off(0x2cu));
    const std::uint32_t actor = adapter.calc_actor_and_push_edi(adata, ah);
    const std::uint32_t ctx0 = memory.load32(Access::arg_ctx_r, adapter.esp_off(0x34u));
    memory.store32(Access::local_actor_w, adapter.esp_off(0x10u), actor);
    const std::uint8_t sk = memory.load8(Access::ctx_skip_flag_r, ctx0 + 0x5bu);
    const bool do_skip = adapter.test_u8_nz(sk);
    memory.store8(Access::local_had_tgt_init_w, adapter.esp_off(0x30u), 0u);
    if (do_skip) {
        adapter.finish_early();
        return Outcome::skipped_flag;
    }

    const std::uint8_t uw = memory.load8(Access::ctx_use_wep_r, ctx0 + 0x618u);
    const std::uint32_t bwt = memory.load32(Access::c_base_wt_r, kBaseThreatWeightAddr);
    adapter.prep_sec1_and_push_ebp(uw, bwt);
    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0x3cu));
    const bool use_wep = adapter.push_esi_and_init_wt();

    bool run_sec1_loop = true;
    if (use_wep) {
        const std::uint32_t winfo = adapter.call_get_weapon_info();
        if (adapter.test_eax_nz(winfo)) {
            const std::uint32_t wr1 = memory.load32(Access::wep_range1_r, winfo + 0xcu);
            const std::uint32_t rlim = memory.load32(Access::c_range_lim_r, kRangeLimitScaleAddr);
            const std::uint32_t cdist = memory.load32(Access::ctx_cur_dist_r, ctx0 + 0x61cu);
            bool set_min_wt = adapter.dist_gt_scaled_range(wr1, rlim, cdist);
            if (!set_min_wt) {
                const std::uint32_t wr2 = memory.load32(Access::wep_range2_r, winfo + 0xcu);
                if (adapter.dist_gt_range(wr2)) {
                    const std::uint32_t wr3 = memory.load32(Access::wep_range3_r, winfo + 0xcu);
                    const std::uint32_t wr4 = memory.load32(Access::wep_range4_r, winfo + 0xcu);
                    const std::uint32_t rfac = memory.load32(Access::c_range_fac_r, kRangeFactorAddr);
                    const std::uint32_t one = memory.load32(Access::c_one_wep_r, kOneFloatAddr);
                    const std::uint32_t mwc = memory.load32(Access::c_min_wt_cmp_r, kMinWeightAddr);
                    if (adapter.compute_wep_weight_le_min(wr3, wr4, rfac, one, mwc)) {
                        set_min_wt = true;
                    } else {
                        const std::uint32_t ew = memory.load32(Access::c_eps_wt_r, kEpsWeightAddr);
                        if (adapter.wt_le_eps(ew)) run_sec1_loop = false;
                    }
                }
            }
            if (set_min_wt) {
                const std::uint32_t mws = memory.load32(Access::c_min_wt_set_r, kMinWeightAddr);
                adapter.load_xmm2(mws);
            }
        }
    }

    if (run_sec1_loop && adapter.bp_gt_zero()) {
        const std::uint32_t arr0 = memory.load32(Access::s1_arg_arr_r, adapter.esp_off(0x44u));
        const std::uint32_t one = memory.load32(Access::s1_one_r, kOneFloatAddr);
        std::uint32_t p = adapter.init_s1_loop(arr0, one);
        for (;;) {
            const std::uint8_t act = memory.load8(Access::s1_item_act_r, p + 0x34u);
            if (adapter.test_u8_nz(act)) {
                const std::uint32_t id = memory.load32(Access::s1_ctx_ideal_r, ctx0 + 0x18u);
                const std::uint32_t d1 = memory.load32(Access::s1_item_d1_r, p + 0x0u);
                if (adapter.f32_gt_load_xmm0(id, d1)) {
                    const std::uint32_t d2 = memory.load32(Access::s1_item_d2_r, p + 0x0u);
                    const std::uint32_t sc = memory.load32(Access::s1_score_r, p + 0x3cu);
                    memory.store32(Access::s1_score_w, p + 0x3cu, adapter.s1_add_score(d2, sc));
                }
            }
            p = adapter.advance_s1_loop();
            if (adapter.loop_done()) break;
        }
    }

    // Section 2: target prop range check
    const std::uint32_t a2 = memory.load32(Access::s2_actor_r, adapter.esp_off(0x18u));
    const std::uint32_t ph = memory.load32(Access::s2_prop_h_r, a2 + 0x30u);
    std::uint32_t ctx = ctx0;
    if (adapter.cmp_neq_neg1(ph)) {
        const std::uint32_t ptbl = memory.load32(Access::s2_prop_tbl_r, kPropTablePtrAddr);
        const std::uint32_t pdata = memory.load32(Access::s2_prop_data_r, ptbl + 0x44u);
        const std::uint32_t prop = adapter.calc_prop_ptr(pdata, ph);
        const std::uint16_t sqi = memory.load16(Access::s2_squad_idx_r, prop + 0x2au);
        if (adapter.cmp_u16_neq_ffff(sqi)) {
            const std::uint32_t scen = memory.load32(Access::s2_scen_r, kScenarioPtrAddr);
            const std::uint32_t sqs = memory.load32(Access::s2_squads_r, scen + 0x244u);
            const std::uint32_t sq = adapter.calc_squad_ptr(sqs, sqi);
            if (!adapter.flags_zf()) {
                const std::uint32_t sqf = memory.load32(Access::s2_squad_flags_r, sq + 0x24u);
                bool sq_ok = adapter.test_u8_mask(static_cast<std::uint8_t>(sqf), 0x10u);
                if (!sq_ok && adapter.test_u8_mask(static_cast<std::uint8_t>(sqf), 0x20u)) {
                    const std::uint16_t sqe = memory.load16(Access::s2_squad_extra_r, sq + 0x4eu);
                    sq_ok = adapter.cmp_u16_neq_ffff(sqe);
                }
                if (sq_ok) {
                    const std::uint32_t pobj = memory.load32(Access::s2_prop_obj_r, prop + 0x80u);
                    if (adapter.cmp_neq_neg1(pobj)) {
                        const std::uint32_t otbl = memory.load32(Access::s2_obj_tbl_r, kObjectTablePtrAddr);
                        const std::uint32_t odata = memory.load32(Access::s2_obj_data_r, otbl + 0x44u);
                        const std::uint32_t ooff = adapter.obj_slot_off(pobj);
                        const std::uint32_t optr = memory.load32(Access::s2_obj_ptr_r, odata + ooff + 8u);
                        const std::uint16_t oteam = memory.load16(Access::s2_obj_team_r, optr + 0x138u);
                        const std::uint32_t a2b = memory.load32(Access::s2_actor2_r, adapter.esp_off(0x18u));
                        const std::uint16_t ateam = memory.load16(Access::s2_actor_team_r, a2b + 0x24u);
                        if (!adapter.call_check_prop_vis(oteam, ateam)) {
                            const std::uint32_t pobj2 = memory.load32(Access::s2_prop_obj2_r, prop + 0x80u);
                            adapter.call_get_unit_bounds(pobj2);
                            const std::uint32_t rmax_sq = memory.load32(Access::s2_rad_max_r, adapter.esp_off(0x40u));
                            const std::uint32_t rmax = adapter.fp_sqrt_prep_center(rmax_sq, pobj2);
                            memory.store32(Access::s2_rad_max_w, adapter.esp_off(0x40u), rmax);
                            const std::uint32_t rmin_sq = memory.load32(Access::s2_rad_min_r, adapter.esp_off(0x38u));
                            const std::uint32_t rmin = adapter.fp_sqrt_pop(rmin_sq);
                            memory.store32(Access::s2_rad_min_w, adapter.esp_off(0x38u), rmin);
                            adapter.call_get_obj_center();

                            if (adapter.bp_gt_zero()) {
                                const std::uint32_t arr2 = memory.load32(Access::s2_arg_arr_r, adapter.esp_off(0x44u));
                                const std::uint32_t rmax_v = memory.load32(Access::s2_r_max_load_r, adapter.esp_off(0x40u));
                                const std::uint32_t rmin_v = memory.load32(Access::s2_r_min_load_r, adapter.esp_off(0x38u));
                                std::uint32_t p = adapter.init_s2_loop(arr2, rmax_v, rmin_v);
                                for (;;) {
                                    const std::uint8_t act = memory.load8(Access::s2_item_act_r, p + 0x38u);
                                    if (adapter.test_u8_nz(act)) {
                                        const std::uint32_t px = memory.load32(Access::s2_px_r, p - 8u);
                                        adapter.fp_push_px(px);
                                        const std::uint32_t bw2 = memory.load32(Access::s2_base_wt_r, kBaseThreatWeightAddr);
                                        const std::uint32_t tx = memory.load32(Access::s2_tx_r, adapter.esp_off(0x28u));
                                        adapter.fp_sub_tx_and_bw(bw2, tx);
                                        const std::uint32_t py = memory.load32(Access::s2_py_r, p - 4u);
                                        adapter.fp_push_py(py);
                                        const std::uint32_t ty = memory.load32(Access::s2_ty_r, adapter.esp_off(0x2cu));
                                        adapter.fp_sub_ty(ty);
                                        const std::uint32_t pz = memory.load32(Access::s2_pz_r, p + 0u);
                                        adapter.fp_push_pz(pz);
                                        const std::uint32_t tz = memory.load32(Access::s2_tz_r, adapter.esp_off(0x30u));
                                        const std::uint32_t dspill = adapter.fp_sub_tz_and_hypot_keep(tz);
                                        memory.store32(Access::s2_dist_spill_w, adapter.esp_off(0x38u), dspill);
                                        const std::uint32_t rm_fp = memory.load32(Access::s2_r_max_fp_r, adapter.esp_off(0x40u));
                                        if (!adapter.fp_cmp_rmax_gt_dist_pop(rm_fp)) {
                                            const std::uint32_t drel = memory.load32(Access::s2_dist_reload_r, adapter.esp_off(0x38u));
                                            if (adapter.xmm3_gt_dist(drel)) {
                                                const std::uint32_t one = memory.load32(Access::s2_one_r, kOneFloatAddr);
                                                adapter.lerp_s2_bonus(one);
                                            }
                                        }
                                        const std::uint32_t sc = memory.load32(Access::s2_score_r, p + 0x40u);
                                        memory.store32(Access::s2_score_w, p + 0x40u, adapter.add_to_xmm0(sc));
                                    }
                                    p = adapter.advance_s2_loop();
                                    if (adapter.loop_done()) break;
                                }
                            }
                            memory.store8(Access::s2_had_tgt_w, adapter.esp_off(0x38u), 1u);
                        }
                    }
                }
            }
        }
        ctx = memory.load32(Access::s2_reload_ctx_r, adapter.esp_off(0x3cu));
    }

    // Section 3: threat arc & proximity scoring
    adapter.clear_ebx();
    const std::uint16_t hthr = memory.load16(Access::s3_has_threats_r, ctx + 0x276u);
    if (!adapter.i16_gt_ebx(hthr) || !adapter.bp_gt_ebx()) {
        adapter.finish_full();
        return Outcome::evaluated_no_threats;
    }

    const std::uint32_t arr3 = memory.load32(Access::s3_arg_arr_r, adapter.esp_off(0x44u));
    std::uint32_t item = adapter.init_s3_outer(arr3);
    memory.store32(Access::s3_item_ptr_init_w, adapter.esp_off(0x1cu), item);
    memory.store32(Access::s3_loop_cnt_init_w, adapter.esp_off(0x24u), std::uint32_t(cnt));

    for (;;) {
        const std::uint8_t act = memory.load8(Access::s3_item_act_r, item - 8u);
        const bool is_act = adapter.test_u8_and_set_edx_pos(act, item);
        memory.store32(Access::s3_t1_init_w, adapter.esp_off(0x44u), adapter.ebx_val());
        memory.store32(Access::s3_t0_init_w, adapter.esp_off(0x10u), adapter.ebx_val());
        memory.store32(Access::s3_t2_init_w, adapter.esp_off(0x14u), adapter.ebx_val());

        if (is_act) {
            const std::uint16_t tcnt0 = memory.load16(Access::s3_thr_cnt_init_r, ctx + 0x274u);
            const std::uint32_t mdi = memory.load32(Access::s3_max_dist_init_r, kMaxThreatDistAddr);
            const bool has_thr = adapter.prep_s3_inner(tcnt0, mdi);
            memory.store32(Access::s3_min_dist_init_w, adapter.esp_off(0x40u), adapter.xmm1_bits());
            if (has_thr) {
                for (;;) {
                    const std::uint32_t entry = adapter.calc_thr_entry(ctx);
                    const std::uint16_t tty = memory.load16(Access::s3_thr_type_r, entry + 0x27cu);
                    const bool ty01 = adapter.test_thr_type_0_or_1(tty);
                    memory.store32(Access::s3_thr_dist_init_w, adapter.esp_off(0x20u), adapter.xmm0_bits());
                    if (ty01) {
                        const std::uint32_t tier = adapter.call_classify_arc_primary(entry);
                        const std::uint32_t ad = memory.load32(Access::s3_arc_dist_r, adapter.esp_off(0x20u));
                        const std::uint32_t md = memory.load32(Access::s3_min_dist_cmp_r, adapter.esp_off(0x40u));
                        if (adapter.f32_gt_xmm1_xmm0(md, ad)) {
                            memory.store32(Access::s3_min_dist_upd_w, adapter.esp_off(0x40u), adapter.xmm0_bits());
                        }
                        const std::uint16_t tty2 = memory.load16(Access::s3_thr_type2_r, entry + 0x27cu);
                        if (adapter.test_u16_zero(tty2)) {
                            const std::uint16_t cur0 = memory.load16(Access::s3_t0_cmp_r, adapter.esp_off(0x10u));
                            if (adapter.i16_le(cur0, static_cast<std::uint16_t>(tier))) {
                                memory.store32(Access::s3_t0_upd_w, adapter.esp_off(0x10u), tier);
                            }
                        } else if (adapter.cmp_u16_eq1(tty2)) {
                            const std::uint16_t cur1 = memory.load16(Access::s3_t1_cmp_r, adapter.esp_off(0x44u));
                            if (adapter.i16_le(cur1, static_cast<std::uint16_t>(tier))) {
                                memory.store32(Access::s3_t1_upd_w, adapter.esp_off(0x44u), tier);
                            }
                        }
                        if (adapter.test_u16_zero(static_cast<std::uint16_t>(tier))) {
                            const std::uint32_t csec = memory.load32(Access::s3_ctx_sec_r, adapter.esp_off(0x3cu));
                            const std::uint8_t cse = memory.load8(Access::s3_ctx_sec_en_r, csec + 0x55u);
                            if (adapter.test_u8_nz(cse)) {
                                const std::uint32_t tier2 = adapter.call_classify_arc_secondary();
                                const std::uint16_t cur2 = memory.load16(Access::s3_t2_cmp_r, adapter.esp_off(0x14u));
                                if (adapter.i16_le(cur2, static_cast<std::uint16_t>(tier2))) {
                                    memory.store32(Access::s3_t2_upd_w, adapter.esp_off(0x14u), tier2);
                                }
                            }
                        }
                        const std::uint32_t mdr = memory.load32(Access::s3_min_dist_rel_r, adapter.esp_off(0x40u));
                        adapter.load_xmm1(mdr);
                        ctx = memory.load32(Access::s3_ctx_rel_r, adapter.esp_off(0x3cu));
                        item = memory.load32(Access::s3_item_rel_r, adapter.esp_off(0x1cu));
                    }
                    adapter.inc_ebx();
                    const std::uint16_t tcnt1 = memory.load16(Access::s3_thr_cnt_cmp_r, ctx + 0x274u);
                    if (!adapter.bx_lt_i16(tcnt1)) break;
                }

                const std::uint32_t t1f = memory.load32(Access::s3_t1_final_r, adapter.esp_off(0x44u));
                if (adapter.i16_ge(static_cast<std::uint16_t>(t1f), 2u)) {
                    adapter.zero_xmm0();
                } else if (adapter.i16_ge(static_cast<std::uint16_t>(t1f), 1u)) {
                    adapter.load_xmm0(memory.load32(Access::s3_t1_bon_r, kRangeLimitScaleAddr));
                } else {
                    const std::uint32_t t0f = memory.load32(Access::s3_t0_final_r, adapter.esp_off(0x10u));
                    if (adapter.i16_ge(static_cast<std::uint16_t>(t0f), 2u)) {
                        adapter.load_xmm0(memory.load32(Access::s3_t0_bon2_r, kMinWeightAddr));
                    } else {
                        const bool ge1 = adapter.i16_ge(static_cast<std::uint16_t>(t0f), 1u);
                        const std::uint32_t b1 = memory.load32(Access::s3_t0_bon1_r, kTier1BonusAddr);
                        adapter.load_xmm0(b1);
                        if (!ge1) adapter.load_xmm0(memory.load32(Access::s3_t_def_bon_r, kTierDefaultBonusAddr));
                    }
                }
            } else {
                adapter.load_xmm0(memory.load32(Access::s3_t_def_bon_r, kTierDefaultBonusAddr));
            }

            const std::uint32_t t2f = memory.load32(Access::s3_t2_final_r, adapter.esp_off(0x14u));
            const bool t2_ge2 = adapter.i16_ge(static_cast<std::uint16_t>(t2f), 2u);
            const std::uint32_t sc1 = memory.load32(Access::s3_score1_r, item + 0u);
            memory.store32(Access::s3_score1_w, item + 0u, adapter.add_to_xmm0_save_xmm2(sc1));
            if (t2_ge2) {
                adapter.zero_xmm0();
            } else {
                const bool t2_ge1 = adapter.i16_ge(static_cast<std::uint16_t>(t2f), 1u);
                const std::uint32_t tb1 = memory.load32(Access::s3_t2_bon1_r, kSecTier1BonusAddr);
                adapter.load_xmm0(tb1);
                if (!t2_ge1) adapter.load_xmm0(memory.load32(Access::s3_t2_bon0_r, kSecTierDefaultBonusAddr));
            }

            const std::uint8_t ht = memory.load8(Access::s3_had_tgt_r, adapter.esp_off(0x38u));
            const bool had_tgt = adapter.test_u8_and_add_xmm2(ht);
            memory.store32(Access::s3_score2_w, item + 0u, adapter.xmm2_bits());

            bool do_clear_ebx = true;
            if (!had_tgt) {
                const std::uint32_t a3 = memory.load32(Access::s3_actor3_r, adapter.esp_off(0x18u));
                const std::uint32_t ctag = memory.load32(Access::s3_char_tag_r, a3 + 0x54u);
                if (adapter.cmp_neq_neg1(ctag)) {
                    do_clear_ebx = false;
                    adapter.clear_ebx();
                    std::uint32_t cur_tag = ctag;
                    std::uint32_t found_def = 0u;
                    for (;;) {
                        const std::uint32_t ttbl = memory.load32(Access::s3_tag_tbl_r, kTagInstancesPtrAddr);
                        const std::uint32_t toff = adapter.tag_slot_off(cur_tag);
                        const std::uint32_t tptr = memory.load32(Access::s3_tag_ptr_r, toff + ttbl + 8u);
                        const std::uint32_t ccnt = memory.load32(Access::s3_char_cnt_r, tptr + 0x5cu);
                        if (adapter.i32_gt_ebx(ccnt)) {
                            found_def = tptr;
                            break;
                        }
                        cur_tag = memory.load32(Access::s3_char_parent_r, tptr + 0x8u);
                        if (!adapter.cmp_neq_neg1(cur_tag)) break;
                    }
                    if (found_def != 0u) {
                        const std::uint32_t blk = memory.load32(Access::s3_char_blk_r, found_def + 0x60u);
                        if (adapter.cmp_neq_ebx(blk)) {
                            const std::uint8_t cf = memory.load8(Access::s3_char_flags_r, blk + 0u);
                            if (adapter.test_u8_mask(cf, 0x4u)) {
                                const std::uint32_t pmax = memory.load32(Access::s3_prox_max_r, kProxDistMaxAddr);
                                if (adapter.f32_gt_xmm0_xmm1(pmax)) {
                                    const std::uint32_t pmin = memory.load32(Access::s3_prox_min_r, kSecTier1BonusAddr);
                                    const bool gt_min = adapter.cmp_xmm1_gt_xmm4(pmin);
                                    const std::uint32_t pwt = memory.load32(Access::s3_prox_wt_r, kTierDefaultBonusAddr);
                                    adapter.set_xmm3_xmm0(pwt);
                                    if (gt_min) {
                                        const std::uint32_t one = memory.load32(Access::s3_prox_one_r, kOneFloatAddr);
                                        const std::uint32_t psc = memory.load32(Access::s3_prox_scale_r, kProxLerpScaleAddr);
                                        adapter.lerp_prox_bonus(one, psc);
                                    }
                                    memory.store32(Access::s3_score3_w, item + 0u, adapter.add_xmm0_to_xmm2());
                                }
                            }
                        }
                    }
                }
            }
            if (do_clear_ebx) adapter.clear_ebx();
        }

        const std::uint32_t lc = memory.load32(Access::s3_loop_cnt_r, adapter.esp_off(0x24u));
        const std::uint32_t nxt = adapter.advance_s3_outer(lc);
        item = adapter.ecx_val();
        memory.store32(Access::s3_item_ptr_upd_w, adapter.esp_off(0x1cu), item);
        memory.store32(Access::s3_loop_cnt_upd_w, adapter.esp_off(0x24u), nxt);
        if (adapter.loop_done()) break;
    }

    adapter.finish_full();
    return Outcome::evaluated_with_threats;
}

} // namespace ai_object_callbacks_score_cover_and_threats
} // namespace halo2::native_ai_object_callbacks_score_cover_and_threats
