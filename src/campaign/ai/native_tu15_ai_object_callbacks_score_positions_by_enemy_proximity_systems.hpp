#pragma once
// Pure native domain logic for AI firing position enemy-proximity scoring (268AE0).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_positions_by_enemy_proximity {

inline constexpr std::uint32_t kMaxRangeSentinelAddr = 0x45695cu;
inline constexpr std::uint32_t kProxScaleAddr = 0x456910u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kWeightConstAddr = 0x46a128u;
inline constexpr std::uint32_t kFiringPosStride = 0x78u;

namespace ai_object_callbacks_score_positions_by_enemy_proximity {

enum class Access : unsigned {
    arg_ctx_r,
    ctx_flag618_r,
    ctx_range_1_r,
    arg_count_r,
    arg_arr_r,
    max_sentinel_r,
    prox_scale_r,
    one_const_r,
    half_const_r,
    weight_const_r,
    pos_active_r,
    pos_dist_cmp_r,
    ctx_range_2_r,
    pos_dist_div_r,
    pos_reject_w,
    ctx_keep_flag_r,
    pos_clear_act_w,
    pos_score_r,
    pos_score_w,
};

enum class Outcome : unsigned {
    skipped,
    scored_positions,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(8u));
    if (!adapter.is_nz_al(memory.load8(Access::ctx_flag618_r, ctx + 0x618u))) {
        adapter.finish();
        return Outcome::skipped;
    }
    const std::uint32_t cr1 = memory.load32(Access::ctx_range_1_r, ctx + 0x61cu);
    if (!adapter.init_zero_and_gt_zero(cr1)) {
        adapter.finish();
        return Outcome::skipped;
    }
    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0xcu));
    if (!adapter.count_positive(cnt)) {
        adapter.finish();
        return Outcome::skipped;
    }
    const std::uint32_t arr = memory.load32(Access::arg_arr_r, adapter.esp_off(0x10u));
    const std::uint32_t ms = memory.load32(Access::max_sentinel_r, kMaxRangeSentinelAddr);
    const std::uint32_t ps = memory.load32(Access::prox_scale_r, kProxScaleAddr);
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
    const std::uint32_t half = memory.load32(Access::half_const_r, kHalfFloatAddr);
    const std::uint32_t wt = memory.load32(Access::weight_const_r, kWeightConstAddr);
    std::uint32_t cur = adapter.init_loop(arr, ms, ps, one, half, wt, cnt);
    for (;;) {
        const std::uint8_t act = memory.load8(Access::pos_active_r, cur + 0x20u);
        if (adapter.cmp_nz_u8(act)) {
            const std::uint32_t d1 = memory.load32(Access::pos_dist_cmp_r, cur + 0u);
            bool do_score = true;
            if (adapter.cmp_sentinel_gt(d1)) {
                const std::uint32_t cr2 = memory.load32(Access::ctx_range_2_r, ctx + 0x61cu);
                const std::uint32_t d2 = memory.load32(Access::pos_dist_div_r, cur + 0u);
                if (adapter.compute_ratio_lt_half(cr2, d2)) {
                    memory.store8(Access::pos_reject_w, cur + 0x21u, 1u);
                    const std::uint8_t kf = memory.load8(Access::ctx_keep_flag_r, ctx + 0x14u);
                    if (!adapter.cmp_nz_u8(kf)) {
                        memory.store8(Access::pos_clear_act_w, cur + 0x20u, 0u);
                        do_score = false;
                    }
                }
                if (do_score) adapter.clamp_ratio_unit();
            } else {
                adapter.set_xmm0_one();
            }
            if (do_score) {
                const std::uint32_t sc = memory.load32(Access::pos_score_r, cur + 0x28u);
                memory.store32(Access::pos_score_w, cur + 0x28u, adapter.mul_weight_add(sc));
            }
        }
        cur = adapter.step_loop(cur);
        if (!adapter.loop_more()) break;
    }
    adapter.finish();
    return Outcome::scored_positions;
}

} // namespace ai_object_callbacks_score_positions_by_enemy_proximity
} // namespace halo2::native_ai_object_callbacks_score_positions_by_enemy_proximity
