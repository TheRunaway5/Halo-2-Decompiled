#pragma once
// Pure native domain logic for campaign environment full fog evaluation (1310F0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_evaluate_fog_state {

inline constexpr std::uint32_t kBspGlobalsPtrAddr = 0x4ecc18u;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kOneFloatConstAddr = 0x46a0d0u;
inline constexpr std::uint32_t kFogEvalCamPosXAddr = 0x4f2d8cu;
inline constexpr std::uint32_t kFogEvalCamPosYAddr = 0x4f2d90u;
inline constexpr std::uint32_t kFogEvalCamPosZAddr = 0x4f2d94u;
inline constexpr std::uint32_t kFogEvalScratchFlag0Addr = 0x4f2d88u;
inline constexpr std::uint32_t kFogEvalScratchFlag1Addr = 0x4f2d89u;
inline constexpr std::uint32_t kFogEvalScratchFlag2Addr = 0x4f2d8au;
inline constexpr std::uint32_t kFogEvalOverrideOut0Addr = 0x4f3008u;
inline constexpr std::uint32_t kFogEvalOverrideOut1Addr = 0x4f300cu;

inline constexpr std::uint32_t kEvaluateAtmTarget = 0x131ac0u;
inline constexpr std::uint32_t kSelectPlanarTarget = 0x1329b0u;
inline constexpr std::uint32_t kClampParamsTarget = 0x132cd0u;
inline constexpr std::uint32_t kBlendLayersTarget = 0x1330e0u;
inline constexpr std::uint32_t kClampPatchyTarget = 0x1336c0u;
inline constexpr std::uint32_t kClassifyModeTarget = 0x1338f0u;

struct FogEvalOutput {
    std::uint32_t fog_mode;
    std::uint32_t composite_color[3];
    std::uint8_t patchy_enabled;
    std::uint8_t patchy_active;
    std::uint8_t pad_12[2];
    std::uint32_t composite_dist;
    std::uint8_t has_composite;
    std::uint8_t pad_19[3];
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
    std::uint32_t blended_color[3];
    std::uint32_t blended_density;
    std::uint32_t patchy_tag;
    std::uint32_t patchy_data[10];
    std::uint8_t patchy_flag;
    std::uint8_t pad_99[3];
    std::uint32_t planar_tag;
    std::uint32_t planar_color[3];
    std::uint32_t planar_density;
    std::uint32_t pad_b0[12];
    std::uint32_t override_val0;
    std::uint32_t pad_e4[2];
    std::uint32_t override_val1;
    std::uint32_t pad_f0[7];
    std::uint32_t planar_depth;
    std::uint32_t pad_110;
    std::uint8_t planar_flag;
    std::uint8_t pad_115[3];
    std::uint32_t planar_transition;
    std::uint32_t atm_blend_weight;
};
static_assert(offsetof(FogEvalOutput, composite_color) == 0x4u);
static_assert(offsetof(FogEvalOutput, patchy_enabled) == 0x10u);
static_assert(offsetof(FogEvalOutput, patchy_active) == 0x11u);
static_assert(offsetof(FogEvalOutput, composite_dist) == 0x14u);
static_assert(offsetof(FogEvalOutput, has_composite) == 0x18u);
static_assert(offsetof(FogEvalOutput, blended_density) == 0x68u);
static_assert(offsetof(FogEvalOutput, patchy_tag) == 0x6cu);
static_assert(offsetof(FogEvalOutput, patchy_flag) == 0x98u);
static_assert(offsetof(FogEvalOutput, planar_tag) == 0x9cu);
static_assert(offsetof(FogEvalOutput, override_val0) == 0xe0u);
static_assert(offsetof(FogEvalOutput, override_val1) == 0xecu);
static_assert(offsetof(FogEvalOutput, planar_flag) == 0x114u);
static_assert(offsetof(FogEvalOutput, atm_blend_weight) == 0x11cu);

namespace campaign_environment_evaluate_fog_state {

enum class Access : unsigned {
    arg_pos_r,
    clear_w,
    arg_patchy_only_1_r,
    patchy_en_init_w,
    bsp_ptr_r,
    patchy_tag_init_w,
    planar_tag_init_w,
    scen_ptr_r,
    arg_enabled_r,
    arg_fwd_r,
    pos_x_r, pos_y_r, pos_z_r,
    cam_y_w, cam_x_w, cam_z_w,
    inside_spill_w, inside_spill_r,
    arg_patchy_only_2_r, fog_mode_w,
    // patchy_only != 0
    one_patchy_r, blend_d_cmp_r, blend_d_gt_r, patchy_en_1_w, patchy_act_1_w, patchy_act_0_w,
    bl_c0_r, comp_c0_bl_w, bl_c1_r, bl_c2_r, comp_c1_bl_w, patchy_en_0_w, comp_c2_bl_w, sky_d_one_w,
    // patchy_only == 0
    pl_d_eq_r, a0_d_eq1_r, one_atm_r, a1_d_eq1_r, bw_eq1_r,
    a0_c0_r, comp_c0_a0_w, a0_c1_r, a0_c2_r, comp_c1_a0_w, comp_c2_a0_w, a0_end_r, comp_d_a0_w,
    a1_d_eq2_r, a0_d_eq2_r, bw_eq2_r,
    a1_c0_r, comp_c0_a1_w, a1_c1_r, a1_c2_r, comp_c1_a1_w, comp_c2_a1_w, a1_end_r, comp_d_a1_w,
    a0_d_eq3_r, a1_d_eq3_r,
    a1_d_bl_r, a0_d_bl_r, bw_bl_r, bw_sub_r,
    a1_c0_bl_r, a0_c0_bl_r, comp_c0_mix_w,
    a1_c1_bl_r, a0_c1_bl_r, comp_c1_mix_w,
    a1_c2_bl_r, a0_c2_bl_r, comp_c2_mix_w,
    a0_end_max_r, a1_end_max_r, a1_end_sel_r, comp_d_mix_w,
    has_comp_w,
    // L1313ba: tag flags & override outs
    tag_table_r,
    pl_tag_end_r, pl_dep_end_r, pl_tr_end_r, pl_tdef_r, pl_tflag_r, pl_flag_w,
    pt_tag_end_r, pt_tdef_r, pt_tflag_r, pt_flag_w,
    ov0_r, ov0_w, ov1_r, ov1_w,
    scratch0_w, scratch1_w, scratch2_w,
};

enum class Outcome : unsigned {
    inactive_or_invalid,
    evaluated_patchy_only,
    evaluated_composite_single_or_skip,
    evaluated_composite_blended,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_push_ebx_ebp();
    const std::uint32_t pos_ptr = memory.load32(Access::arg_pos_r, adapter.esp_off(0xcu));
    const std::uint32_t fog = adapter.save_regs_and_init_clear();
    std::uint32_t cursor = fog;
    const std::uint32_t delta = adapter.direction_backward() ? 0xfffffffcu : 4u;
    for (std::uint32_t rem = 0x48u; rem > 0u; --rem) {
        memory.store32(Access::clear_w, cursor, 0u);
        cursor += delta;
        adapter.step_clear(cursor, rem - 1u);
    }

    const std::uint8_t po1 = memory.load8(Access::arg_patchy_only_1_r, adapter.esp_off(0x1cu));
    adapter.set_eax_neg1();
    memory.store8(Access::patchy_en_init_w, fog + 0x10u, po1);
    const std::uint32_t bsp = memory.load32(Access::bsp_ptr_r, kBspGlobalsPtrAddr);
    const bool bsp_ok = adapter.test_ecx_nonzero(bsp);
    memory.store32(Access::patchy_tag_init_w, fog + 0x6cu, 0xffffffffu);
    memory.store32(Access::planar_tag_init_w, fog + 0x9cu, 0xffffffffu);

    bool valid = bsp_ok;
    if (valid) {
        const std::uint32_t scen = memory.load32(Access::scen_ptr_r, kScenarioPtrAddr);
        valid = adapter.test_ecx_nonzero(scen);
    }
    if (valid) valid = adapter.cluster_not_invalid();
    if (valid) {
        const std::uint8_t en = memory.load8(Access::arg_enabled_r, adapter.esp_off(0x20u));
        valid = adapter.test_al_nonzero(en);
    }

    if (!valid) {
        adapter.pop_epilog_head();
        memory.store8(Access::scratch0_w, kFogEvalScratchFlag0Addr, 0u);
        memory.store8(Access::scratch1_w, kFogEvalScratchFlag1Addr, 0u);
        memory.store8(Access::scratch2_w, kFogEvalScratchFlag2Addr, 0u);
        adapter.finish();
        return Outcome::inactive_or_invalid;
    }

    const std::uint32_t fwd_ptr = memory.load32(Access::arg_fwd_r, adapter.esp_off(0x18u));
    adapter.set_edx_pos(pos_ptr);
    const std::uint32_t px = memory.load32(Access::pos_x_r, pos_ptr + 0u);
    const std::uint32_t py = memory.load32(Access::pos_y_r, pos_ptr + 4u);
    const std::uint32_t pz = memory.load32(Access::pos_z_r, pos_ptr + 8u);
    adapter.push_esi_edi(fog, fwd_ptr);
    memory.store32(Access::cam_y_w, kFogEvalCamPosYAddr, py);
    adapter.push_ebx_and_set_ecx_pos(pos_ptr);
    memory.store32(Access::cam_x_w, kFogEvalCamPosXAddr, px);
    memory.store32(Access::cam_z_w, kFogEvalCamPosZAddr, pz);
    adapter.call_evaluate_atm();

    adapter.call_select_planar(fwd_ptr, pos_ptr);
    adapter.set_ecx_fog(fog);
    memory.store8(Access::inside_spill_w, adapter.esp_off(0x20u), adapter.al_val());
    adapter.call_clamp_params();

    const std::uint8_t inside = memory.load8(Access::inside_spill_r, adapter.esp_off(0x20u));
    adapter.call_blend_layers(inside, pos_ptr);
    adapter.set_ecx_fog(fog);
    adapter.call_clamp_patchy();
    adapter.call_classify_mode();

    adapter.zero_xmm5_and_copy_mode();
    const std::uint8_t po2 = memory.load8(Access::arg_patchy_only_2_r, adapter.esp_off(0x1cu));
    const bool patchy_only = adapter.test_al_nonzero(po2);
    memory.store32(Access::fog_mode_w, fog + 0x0u, adapter.ecx_val());
    adapter.set_ebx_one();

    Outcome outcome = Outcome::evaluated_composite_single_or_skip;
    if (patchy_only) {
        outcome = Outcome::evaluated_patchy_only;
        const std::uint32_t one = memory.load32(Access::one_patchy_r, kOneFloatConstAddr);
        const std::uint32_t bd = memory.load32(Access::blend_d_cmp_r, fog + 0x68u);
        if (adapter.one_gt_density(one, bd)) {
            const std::uint32_t bd2 = memory.load32(Access::blend_d_gt_r, fog + 0x68u);
            const bool bd_pos = adapter.gt_xmm5(bd2);
            memory.store8(Access::patchy_en_1_w, fog + 0x10u, 1u);
            if (bd_pos) {
                adapter.set_eax_one();
                memory.store8(Access::patchy_act_1_w, fog + 0x11u, 1u);
            } else {
                adapter.zero_eax();
                memory.store8(Access::patchy_act_0_w, fog + 0x11u, 0u);
            }
        } else {
            const std::uint32_t src = adapter.set_eax_off(fog, 0x5cu);
            const std::uint32_t c0 = memory.load32(Access::bl_c0_r, src + 0u);
            const std::uint32_t dst = adapter.set_edx_off(fog, 0x4u);
            memory.store32(Access::comp_c0_bl_w, dst + 0u, c0);
            const std::uint32_t c1 = memory.load32(Access::bl_c1_r, src + 4u);
            const std::uint32_t c2 = memory.load32(Access::bl_c2_r, src + 8u);
            memory.store32(Access::comp_c1_bl_w, dst + 4u, c1);
            memory.store8(Access::patchy_en_0_w, fog + 0x10u, 0u);
            memory.store32(Access::comp_c2_bl_w, dst + 8u, c2);
            memory.store32(Access::sky_d_one_w, fog + 0x58u, adapter.xmm0_bits());
        }
    } else {
        const std::uint32_t pld = memory.load32(Access::pl_d_eq_r, fog + 0xacu);
        if (adapter.ucomiss_eq_xmm5(pld)) {
            const std::uint32_t a0d = memory.load32(Access::a0_d_eq1_r, fog + 0x28u);
            const std::uint32_t one = memory.load32(Access::one_atm_r, kOneFloatConstAddr);
            bool pick_a0 = false;
            if (adapter.ucomiss_eq_one_init(a0d, one)) {
                const std::uint32_t a1d = memory.load32(Access::a1_d_eq1_r, fog + 0x40u);
                if (adapter.ucomiss_eq_xmm5(a1d)) {
                    pick_a0 = true;
                } else {
                    const std::uint32_t bw = memory.load32(Access::bw_eq1_r, fog + 0x11cu);
                    if (adapter.ucomiss_eq_xmm3(bw)) pick_a0 = true;
                }
            }
            if (pick_a0) {
                const std::uint32_t src = adapter.set_edx_off(fog, 0x1cu);
                const std::uint32_t c0 = memory.load32(Access::a0_c0_r, src + 0u);
                const std::uint32_t dst = adapter.set_eax_off(fog, 0x4u);
                memory.store32(Access::comp_c0_a0_w, dst + 0u, c0);
                const std::uint32_t c1 = memory.load32(Access::a0_c1_r, src + 4u);
                const std::uint32_t c2 = memory.load32(Access::a0_c2_r, src + 8u);
                memory.store32(Access::comp_c1_a0_w, dst + 4u, c1);
                memory.store32(Access::comp_c2_a0_w, dst + 8u, c2);
                const std::uint32_t en = memory.load32(Access::a0_end_r, fog + 0x30u);
                memory.store32(Access::comp_d_a0_w, fog + 0x14u, en);
                memory.store8(Access::has_comp_w, fog + 0x18u, 1u);
            } else {
                const std::uint32_t a1d = memory.load32(Access::a1_d_eq2_r, fog + 0x40u);
                bool pick_a1 = false;
                if (adapter.ucomiss_eq_xmm3(a1d)) {
                    const std::uint32_t a0d2 = memory.load32(Access::a0_d_eq2_r, fog + 0x28u);
                    if (adapter.ucomiss_eq_xmm5(a0d2)) {
                        pick_a1 = true;
                    } else {
                        const std::uint32_t bw = memory.load32(Access::bw_eq2_r, fog + 0x11cu);
                        if (adapter.ucomiss_eq_xmm5(bw)) pick_a1 = true;
                    }
                }
                if (pick_a1) {
                    const std::uint32_t src = adapter.set_edx_off(fog, 0x34u);
                    const std::uint32_t c0 = memory.load32(Access::a1_c0_r, src + 0u);
                    const std::uint32_t dst = adapter.set_eax_off(fog, 0x4u);
                    memory.store32(Access::comp_c0_a1_w, dst + 0u, c0);
                    const std::uint32_t c1 = memory.load32(Access::a1_c1_r, src + 4u);
                    const std::uint32_t c2 = memory.load32(Access::a1_c2_r, src + 8u);
                    memory.store32(Access::comp_c1_a1_w, dst + 4u, c1);
                    memory.store32(Access::comp_c2_a1_w, dst + 8u, c2);
                    const std::uint32_t en = memory.load32(Access::a1_end_r, fog + 0x48u);
                    memory.store32(Access::comp_d_a1_w, fog + 0x14u, en);
                    memory.store8(Access::has_comp_w, fog + 0x18u, 1u);
                } else {
                    const std::uint32_t a0d3 = memory.load32(Access::a0_d_eq3_r, fog + 0x28u);
                    bool do_mix = adapter.ucomiss_eq_xmm3(a0d3);
                    if (!do_mix) {
                        const std::uint32_t a1d3 = memory.load32(Access::a1_d_eq3_r, fog + 0x40u);
                        do_mix = adapter.ucomiss_eq_xmm3(a1d3);
                    }
                    if (do_mix) {
                        outcome = Outcome::evaluated_composite_blended;
                        const std::uint32_t a1db = memory.load32(Access::a1_d_bl_r, fog + 0x40u);
                        const std::uint32_t a0db = memory.load32(Access::a0_d_bl_r, fog + 0x28u);
                        const std::uint32_t bw1 = memory.load32(Access::bw_bl_r, fog + 0x11cu);
                        const std::uint32_t bw2 = memory.load32(Access::bw_sub_r, fog + 0x11cu);
                        adapter.prepare_mix_weights(a1db, a0db, bw1, bw2);
                        const std::uint32_t a1r = memory.load32(Access::a1_c0_bl_r, fog + 0x34u);
                        const std::uint32_t a0r = memory.load32(Access::a0_c0_bl_r, fog + 0x1cu);
                        memory.store32(Access::comp_c0_mix_w, fog + 0x4u, adapter.mix_r_channel(a1r, a0r));
                        const std::uint32_t a1g = memory.load32(Access::a1_c1_bl_r, fog + 0x38u);
                        const std::uint32_t a0g = memory.load32(Access::a0_c1_bl_r, fog + 0x20u);
                        memory.store32(Access::comp_c1_mix_w, fog + 0x8u, adapter.mix_g_channel(a1g, a0g));
                        const std::uint32_t a1b = memory.load32(Access::a1_c2_bl_r, fog + 0x3cu);
                        const std::uint32_t a0b = memory.load32(Access::a0_c2_bl_r, fog + 0x24u);
                        memory.store32(Access::comp_c2_mix_w, fog + 0xcu, adapter.mix_b_channel(a1b, a0b));
                        const std::uint32_t e0 = memory.load32(Access::a0_end_max_r, fog + 0x30u);
                        const std::uint32_t e1 = memory.load32(Access::a1_end_max_r, fog + 0x48u);
                        if (!adapter.gt_f32_xmm0(e0, e1)) {
                            adapter.set_xmm0(memory.load32(Access::a1_end_sel_r, fog + 0x48u));
                        }
                        memory.store32(Access::comp_d_mix_w, fog + 0x14u, adapter.xmm0_bits());
                        memory.store8(Access::has_comp_w, fog + 0x18u, 1u);
                    }
                }
            }
        }
    }

    // L1313ba: check planar tag flags & patchy tag flags + publish overrides
    const bool is_mode3 = adapter.cmp_ecx_mode3();
    const std::uint32_t ttbl = memory.load32(Access::tag_table_r, kTagInstancesPtrAddr);
    if (is_mode3) {
        const std::uint32_t ptag = memory.load32(Access::pl_tag_end_r, fog + 0x9cu);
        if (adapter.not_invalid_ecx(ptag)) {
            const std::uint32_t dep = memory.load32(Access::pl_dep_end_r, fog + 0x10cu);
            if (adapter.ucomiss_eq_xmm5(dep)) {
                const std::uint32_t tr = memory.load32(Access::pl_tr_end_r, fog + 0x118u);
                if (adapter.ucomiss_eq_xmm5(tr)) {
                    const std::uint32_t tdef = memory.load32(Access::pl_tdef_r, ttbl + adapter.tag_off_ecx(ptag) + 8u);
                    const std::uint8_t tf = memory.load8(Access::pl_tflag_r, tdef + 0u);
                    if (adapter.test_u8_bit0(tf)) {
                        memory.store8(Access::pl_flag_w, fog + 0x114u, 1u);
                    }
                }
            }
        }
    }

    const std::uint32_t pt = memory.load32(Access::pt_tag_end_r, fog + 0x6cu);
    if (adapter.not_invalid_eax(pt)) {
        const std::uint32_t tdef = memory.load32(Access::pt_tdef_r, ttbl + adapter.tag_off_eax(pt) + 8u);
        const std::uint8_t tf = memory.load8(Access::pt_tflag_r, tdef + 0u);
        const std::uint8_t bit1 = adapter.extract_bit1(tf);
        memory.store8(Access::pt_flag_w, fog + 0x98u, bit1);
    }

    memory.store32(Access::ov0_w, kFogEvalOverrideOut0Addr, adapter.set_xmm0_ret(memory.load32(Access::ov0_r, fog + 0xe0u)));
    memory.store32(Access::ov1_w, kFogEvalOverrideOut1Addr, adapter.set_xmm0_ret(memory.load32(Access::ov1_r, fog + 0xecu)));

    adapter.pop_epilog_head();
    memory.store8(Access::scratch0_w, kFogEvalScratchFlag0Addr, 0u);
    memory.store8(Access::scratch1_w, kFogEvalScratchFlag1Addr, 0u);
    memory.store8(Access::scratch2_w, kFogEvalScratchFlag2Addr, 0u);
    adapter.finish();
    return outcome;
}

} // namespace campaign_environment_evaluate_fog_state
} // namespace halo2::native_campaign_environment_evaluate_fog_state
