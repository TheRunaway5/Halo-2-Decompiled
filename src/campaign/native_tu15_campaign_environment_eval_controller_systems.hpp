#pragma once
// Pure native domain logic for recursive environment controller curve evaluation (137AC0).
#include <cstdint>

namespace halo2::native_campaign_environment_eval_controller {

inline constexpr std::uint32_t kEnvControllersPtrAddr = 0x4f3010u;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kEvalRangeCurveTarget = 0x13de70u;
inline constexpr std::uint32_t kEvalScalarCurveTarget = 0x13e670u;
inline constexpr std::uint32_t kEvalControllerSelfTarget = 0x137ac0u;

namespace campaign_environment_eval_controller {

enum class Access : unsigned {
    arg_idx_r,
    bank_ptr_r,
    scenario_ptr_r,
    ctrl_accum_r,
    arg_input_r,
    entries_ptr_r,
    parent_idx_r,
    arg_input_w,
    ctrl_count_r,
    parent_grand_idx_r,
    arg_input_range_r,
    parent_idx_reload_r,
    arg_idx_curve_w,
    parent_val_r,
    arg_input_rec_w,
    arg_input_rec_r1,
    arg_input_rec_w2,
    arg_input_rec_r2,
    curve_data_ptr_r,
    curve_flags_r,
    arg_idx_curve_r,
    curve_min_r,
    curve_max_r,
    one_const_r,
    arg_input_scalar_r,
};

enum class Outcome : unsigned {
    null_ctrl,
    evaluated_scalar,
    skipped_grandparent,
    evaluated_range_raw,
    evaluated_range_lerp,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t idx = memory.load32(Access::arg_idx_r, adapter.esp_off(4u));
    adapter.enter_and_push_ebx(idx);
    const std::uint32_t bank = memory.load32(Access::bank_ptr_r, kEnvControllersPtrAddr);
    const std::uint32_t ctrl = adapter.compute_ctrl_ptr(idx, bank);
    if (adapter.is_zero32(ctrl)) {
        adapter.finish_null();
        return Outcome::null_ctrl;
    }
    const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioPtrAddr);
    const std::uint32_t accum = memory.load32(Access::ctrl_accum_r, ctrl + 0x18u);
    const std::uint32_t in_val = memory.load32(Access::arg_input_r, adapter.esp_off(0xcu));
    const std::uint32_t sum_bits = adapter.add_accum_and_push_esi_edi(accum, in_val);
    const std::uint32_t entries = memory.load32(Access::entries_ptr_r, scen + 0x3c4u);
    const std::uint32_t desc = adapter.compute_desc(entries, idx);
    const std::uint16_t pidx_raw = static_cast<std::uint16_t>(memory.load16(Access::parent_idx_r, desc + 0x16u));
    const bool pidx_neg = adapter.test_pidx16(pidx_raw);
    memory.store32(Access::arg_input_w, adapter.esp_off(0x14u), sum_bits);

    std::uint32_t clamped = 0u;
    if (pidx_neg) {
        clamped = adapter.clear_ecx_zero();
    } else {
        const std::uint32_t cnt = memory.load32(Access::ctrl_count_r, scen + 0x3c0u);
        clamped = adapter.clamp_pidx(pidx_raw, cnt);
    }
    if (!adapter.pidx_matches_clamped(pidx_raw, clamped)) {
        const std::uint32_t in_s = memory.load32(Access::arg_input_scalar_r, adapter.esp_off(0x14u));
        adapter.call_scalar_curve(desc + 0xcu, in_s);
        adapter.finish_pops();
        return Outcome::evaluated_scalar;
    }
    const std::uint32_t pdesc_off = adapter.pdesc_mul3();
    const std::uint16_t gp_idx = static_cast<std::uint16_t>(memory.load16(Access::parent_grand_idx_r, entries + pdesc_off * 8u + 0x16u));
    if (!adapter.is_neg_one16(gp_idx)) {
        adapter.finish_pops();
        return Outcome::skipped_grandparent;
    }
    const std::uint32_t in_r = memory.load32(Access::arg_input_range_r, adapter.esp_off(0x14u));
    adapter.call_range_curve(desc + 0xcu, in_r);
    const std::uint16_t pidx2 = static_cast<std::uint16_t>(memory.load16(Access::parent_idx_reload_r, desc + 0x16u));
    const std::uint32_t pctrl = adapter.compute_parent_ctrl(pidx2, bank);
    const bool pctrl_null = adapter.is_zero32(pctrl);
    memory.store32(Access::arg_idx_curve_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
    adapter.set_xmm0_zero();
    if (!pctrl_null) {
        const std::uint32_t pval = memory.load32(Access::parent_val_r, pctrl);
        adapter.call_self_recursive(pval);
        memory.store32(Access::arg_input_rec_w, adapter.esp_off(0x14u), adapter.xmm0_bits());
        const std::uint32_t r1 = memory.load32(Access::arg_input_rec_r1, adapter.esp_off(0x14u));
        memory.store32(Access::arg_input_rec_w2, adapter.esp_off(0x14u), r1);
        memory.load32(Access::arg_input_rec_r2, adapter.esp_off(0x14u));
    }
    const std::uint32_t cdata = memory.load32(Access::curve_data_ptr_r, desc + 0x10u);
    const std::uint8_t cflags = memory.load8(Access::curve_flags_r, cdata + 1u);
    const bool flags_nz = adapter.test_curve_flags(cflags);
    const std::uint32_t rcurve = memory.load32(Access::arg_idx_curve_r, adapter.esp_off(0x10u));
    adapter.mul_xmm0(rcurve);
    if (flags_nz) {
        adapter.finish_pops();
        return Outcome::evaluated_range_raw;
    }
    const bool gt_zero = adapter.cmp_zero_vs_xmm0();
    const std::uint32_t cmin = memory.load32(Access::curve_min_r, cdata + 4u);
    const std::uint32_t cmax = memory.load32(Access::curve_max_r, cdata + 8u);
    adapter.load_range_bounds(cmin, cmax);
    if (!gt_zero) {
        adapter.clamp_xmm0_to_xmm3();
    } else {
        const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
        adapter.clamp_xmm0_to_one(one);
    }
    adapter.lerp_and_finish();
    return Outcome::evaluated_range_lerp;
}

} // namespace campaign_environment_eval_controller
} // namespace halo2::native_campaign_environment_eval_controller
