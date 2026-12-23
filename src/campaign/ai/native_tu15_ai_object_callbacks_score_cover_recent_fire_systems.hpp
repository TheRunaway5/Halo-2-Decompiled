#pragma once
// Pure native domain logic for AI cover recent-fire scoring callback (269940).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_cover_recent_fire {

inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kFireThresholdAddr = 0x46a10cu;
inline constexpr std::uint32_t kFireBonusAddr = 0x46a108u;
inline constexpr std::uint32_t kMaxDurationSecAddr = 0x46a110u;
inline constexpr std::uint32_t kTierStepWeightAddr = 0x46a100u;

namespace ai_object_callbacks_score_cover_recent_fire {

enum class Access : unsigned {
    arg_pos_r,
    arg_ctx_r,
    ctx_skip_flag_r,
    tglob_ptr_r,
    cur_tick_r,
    pos_type_r,
    fire_thresh_r,
    pos_dist_r,
    ctx_flag10_r,
    pos_score1_r, fire_bonus_r, pos_score1_w,
    pos_reject_w, ctx_flag14_r, pos_clear_act_w,
    pos_act_check_r,
    max_dur_r,
    tick_rate_r,
    spill_f_w, spill_f_r, spill_i_w, spill_i_r,
    tick_dt_r,
    pos_score2_r, pos_score2_w,
    tier_weight_r, pos_score3_w,
    pos_act_ret_r,
};

enum class Outcome : unsigned {
    null_pos,
    skipped_by_ctx,
    inactive_after_check,
    scored_active,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t pos = memory.load32(Access::arg_pos_r, adapter.esp_off(0xcu));
    if (!adapter.is_nz_ecx(pos)) {
        adapter.finish_null();
        return Outcome::null_pos;
    }
    adapter.push_ebp();
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(0xcu));
    const std::uint8_t skip = memory.load8(Access::ctx_skip_flag_r, ctx + 0x11u);
    if (adapter.is_nz_al(skip)) {
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_ebp();
        return Outcome::skipped_by_ctx;
    }
    adapter.push_ebx();
    const std::uint32_t tg = memory.load32(Access::tglob_ptr_r, kGameTimeGlobalsPtrAddr);
    const std::uint32_t now_tick = memory.load32(Access::cur_tick_r, tg + 8u);
    adapter.push_esi_edi_init();
    const std::uint16_t ptype = memory.load16(Access::pos_type_r, pos + 8u);
    bool cleared_dl = false;
    std::uint32_t fire_tick = 0xffffffffu;
    std::uint32_t tier = 0u;
    if (adapter.ptype_is_zero_and_dl1(ptype)) {
        const std::uint32_t th = memory.load32(Access::fire_thresh_r, kFireThresholdAddr);
        const std::uint32_t dist = memory.load32(Access::pos_dist_r, pos + 0x18u);
        if (adapter.thresh_gt_dist(th, dist)) {
            fire_tick = now_tick;
            tier = 7u;
            cleared_dl = true;
            adapter.set_recent_fire_state(now_tick);
        }
    }
    const std::uint8_t f10 = memory.load8(Access::ctx_flag10_r, ctx + 0x10u);
    if (adapter.cmp_nz_u8(f10)) {
        if (!adapter.test_dl_zero()) {
            const std::uint32_t sc = memory.load32(Access::pos_score1_r, pos + 0x54u);
            const std::uint32_t fb = memory.load32(Access::fire_bonus_r, kFireBonusAddr);
            memory.store32(Access::pos_score1_w, pos + 0x54u, adapter.add_f32(sc, fb));
        }
    } else {
        if (adapter.test_dl_zero()) {
            memory.store8(Access::pos_reject_w, pos + 0x4du, 1u);
            const std::uint8_t f14 = memory.load8(Access::ctx_flag14_r, ctx + 0x14u);
            if (!adapter.is_nz_dl(f14)) {
                memory.store8(Access::pos_clear_act_w, pos + 0x4cu, 0u);
            }
        }
    }
    const std::uint8_t act = memory.load8(Access::pos_act_check_r, pos + 0x4cu);
    if (!adapter.is_nz_dl(act)) {
        adapter.pop_saved3();
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_ebp();
        return Outcome::inactive_after_check;
    }
    const std::uint32_t md = memory.load32(Access::max_dur_r, kMaxDurationSecAddr);
    if (adapter.has_fire_tick_and_init(fire_tick, md)) {
        const std::uint16_t tr = memory.load16(Access::tick_rate_r, tg + 2u);
        const std::uint32_t sf = adapter.scale_tick_rate(tr);
        memory.store32(Access::spill_f_w, adapter.esp_off(0x1cu), sf);
        const std::uint32_t sf2 = memory.load32(Access::spill_f_r, adapter.esp_off(0x1cu));
        memory.store32(Access::spill_i_w, adapter.esp_off(0x18u), adapter.fp_round_int(sf2));
        const std::uint32_t max_ticks = memory.load32(Access::spill_i_r, adapter.esp_off(0x18u));
        const int elapsed_case = adapter.check_elapsed_ticks(max_ticks, fire_tick, now_tick);
        if (elapsed_case == 1) {
            const std::uint32_t dt = memory.load32(Access::tick_dt_r, tg + 4u);
            adapter.compute_elapsed_sec(now_tick, fire_tick, dt);
        } else if (elapsed_case == 0) {
            adapter.set_xmm1_max_dur();
        }
    } else {
        adapter.set_xmm1_max_dur();
    }
    const bool tier_lt4 = adapter.cmp_tier_lt4(tier);
    const std::uint32_t sc2 = memory.load32(Access::pos_score2_r, pos + 0x54u);
    memory.store32(Access::pos_score2_w, pos + 0x54u, adapter.add_xmm1_to_sc(sc2));
    adapter.set_xmm1_zero();
    if (tier_lt4) {
        const std::uint32_t tw = memory.load32(Access::tier_weight_r, kTierStepWeightAddr);
        adapter.compute_tier_bonus(tier, tw);
    }
    memory.store32(Access::pos_score3_w, pos + 0x54u, adapter.add_xmm1_final());
    adapter.pop_saved3();
    (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
    adapter.finish_ret_ebp();
    (void)cleared_dl;
    return Outcome::scored_active;
}

} // namespace ai_object_callbacks_score_cover_recent_fire
} // namespace halo2::native_ai_object_callbacks_score_cover_recent_fire
