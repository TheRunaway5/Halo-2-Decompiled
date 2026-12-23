#pragma once
// Pure native domain logic for AI firing position distance-band scoring (268880).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_positions_by_distance_bands {

inline constexpr std::uint32_t kBandRatioConstAddr = 0x46a11cu;
inline constexpr std::uint32_t kBandWeight1Addr = 0x46a128u;
inline constexpr std::uint32_t kBandWeight2Addr = 0x46a110u;
inline constexpr std::uint32_t kFiringPosStride = 0x78u;

namespace ai_object_callbacks_score_positions_by_distance_bands {

enum class Access : unsigned {
    arg_count_r,
    arg_arr_r,
    ratio_const_r,
    weight1_const_r,
    weight2_const_r,
    arg_ctx_r,
    pos_active_r,
    ctx_min1_r, pos_d1_cmp_r,
    ctx_min2_r, pos_d2_cmp_r,
    pos_d3_r, ctx_min3_r, ctx_min4_r,
    ctx_max1_r, pos_d4_cmp_r, pos_d5_r,
    pos_score1_r, pos_score1_w,
    ctx_flag618_r,
    ctx_lo_r, pos_dsq1_r,
    ctx_hi_r, pos_dsq2_r,
    pos_dsq3_r, ctx_lo2_r, w2_fp_r, ctx_hi2_r, ctx_lo3_r,
    spill_band_w, spill_band_r,
    pos_score2_w,
};

enum class Outcome : unsigned {
    empty_count,
    scored_positions,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0xcu));
    if (!adapter.count_positive(cnt)) {
        adapter.finish_early();
        return Outcome::empty_count;
    }
    const std::uint32_t arr = memory.load32(Access::arg_arr_r, adapter.esp_off(0x10u));
    const std::uint32_t rc = memory.load32(Access::ratio_const_r, kBandRatioConstAddr);
    const std::uint32_t w1 = memory.load32(Access::weight1_const_r, kBandWeight1Addr);
    const std::uint32_t w2 = memory.load32(Access::weight2_const_r, kBandWeight2Addr);
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(8u));
    std::uint32_t cur = adapter.init_loop(arr, rc, w1, w2, cnt);
    for (;;) {
        const std::uint8_t act = memory.load8(Access::pos_active_r, cur + 0x34u);
        if (adapter.is_nz_bl(act)) {
            const std::uint32_t m1 = memory.load32(Access::ctx_min1_r, ctx + 8u);
            const std::uint32_t d1 = memory.load32(Access::pos_d1_cmp_r, cur + 0u);
            if (adapter.cmp_min_le_dist(m1, d1)) {
                const std::uint32_t m2 = memory.load32(Access::ctx_min2_r, ctx + 8u);
                const std::uint32_t d2 = memory.load32(Access::pos_d2_cmp_r, cur + 0u);
                if (adapter.cmp_mid_gt_dist(m2, d2)) {
                    const std::uint32_t d3 = memory.load32(Access::pos_d3_r, cur + 0u);
                    const std::uint32_t m3 = memory.load32(Access::ctx_min3_r, ctx + 8u);
                    const std::uint32_t m4 = memory.load32(Access::ctx_min4_r, ctx + 8u);
                    adapter.compute_near_ramp(d3, m3, m4);
                } else {
                    const std::uint32_t mx = memory.load32(Access::ctx_max1_r, ctx + 0x18u);
                    const std::uint32_t d4 = memory.load32(Access::pos_d4_cmp_r, cur + 0u);
                    if (adapter.cmp_max_gt_dist(mx, d4)) {
                        const std::uint32_t d5 = memory.load32(Access::pos_d5_r, cur + 0u);
                        adapter.compute_far_ramp(d5);
                    }
                }
            }
            const std::uint32_t sc1 = memory.load32(Access::pos_score1_r, cur + 0x3cu);
            memory.store32(Access::pos_score1_w, cur + 0x3cu, adapter.add_xmm0_to_xmm1(sc1));
            const std::uint8_t f618 = memory.load8(Access::ctx_flag618_r, ctx + 0x618u);
            if (adapter.is_nz_bl(f618)) {
                const std::uint32_t lo = memory.load32(Access::ctx_lo_r, ctx + 0xcu);
                const std::uint32_t dsq1 = memory.load32(Access::pos_dsq1_r, cur + 0x18u);
                if (adapter.cmp_sq_gt_dsq(lo, dsq1)) {
                    adapter.set_xmm0_zero();
                } else {
                    const std::uint32_t hi = memory.load32(Access::ctx_hi_r, ctx + 0x10u);
                    const std::uint32_t dsq2 = memory.load32(Access::pos_dsq2_r, cur + 0x18u);
                    if (adapter.cmp_sq_gt_dsq(hi, dsq2)) {
                        const std::uint32_t dsq3 = memory.load32(Access::pos_dsq3_r, cur + 0x18u);
                        const std::uint32_t lo2 = memory.load32(Access::ctx_lo2_r, ctx + 0xcu);
                        const std::uint32_t w2fp = memory.load32(Access::w2_fp_r, kBandWeight2Addr);
                        const std::uint32_t hi2 = memory.load32(Access::ctx_hi2_r, ctx + 0x10u);
                        const std::uint32_t lo3 = memory.load32(Access::ctx_lo3_r, ctx + 0xcu);
                        const std::uint32_t sp = adapter.fp_sqrt_ramp(dsq3, lo2, w2fp, hi2, lo3);
                        memory.store32(Access::spill_band_w, adapter.esp_off(0x10u), sp);
                        adapter.set_xmm0(memory.load32(Access::spill_band_r, adapter.esp_off(0x10u)));
                    } else {
                        adapter.set_xmm0_w2();
                    }
                }
                memory.store32(Access::pos_score2_w, cur + 0x3cu, adapter.add_xmm0_to_current_xmm1());
            }
        }
        cur = adapter.step_loop(cur);
        if (!adapter.loop_more()) break;
    }
    adapter.finish_loop();
    return Outcome::scored_positions;
}

} // namespace ai_object_callbacks_score_positions_by_distance_bands
} // namespace halo2::native_ai_object_callbacks_score_positions_by_distance_bands
