#pragma once
// Pure native domain logic for AI firing position time-window scoring (268490).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_firing_positions_by_time {

inline constexpr std::uint32_t kTimeBonusScaleAddr = 0x46a118u;
inline constexpr std::uint32_t kFiringPosStride = 0x78u;

namespace ai_object_callbacks_score_firing_positions_by_time {

enum class Access : unsigned {
    arg_count_r,
    arg_arr_r,
    arg_ctx_r,
    bonus_const_r,
    pos_active_r,
    ctx_time_r,
    pos_tmin_1_r,
    pos_tmax_r,
    ctx_window_r,
    pos_tmin_2_r,
    pos_tmin_3_r,
    pos_score_r,
    pos_score_w,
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
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(8u));
    const std::uint32_t bonus = memory.load32(Access::bonus_const_r, kTimeBonusScaleAddr);
    std::uint32_t cur = adapter.init_loop(arr, bonus, cnt);
    for (;;) {
        const std::uint8_t act = memory.load8(Access::pos_active_r, cur + 0x24u);
        if (adapter.is_nonzero_bl(act)) {
            const std::uint32_t ct = memory.load32(Access::ctx_time_r, ctx + 0x684u);
            const std::uint32_t tmin = memory.load32(Access::pos_tmin_1_r, cur + 0u);
            if (adapter.time_le_tmin(ct, tmin)) {
                const std::uint32_t tmax = memory.load32(Access::pos_tmax_r, cur + 4u);
                if (adapter.time_le_tmax(tmax)) {
                    const std::uint32_t cw = memory.load32(Access::ctx_window_r, ctx + 0x688u);
                    if (adapter.window_gt_zero(cw)) {
                        const std::uint32_t tmin2 = memory.load32(Access::pos_tmin_2_r, cur + 0u);
                        if (adapter.window_le_tmin(tmin2)) {
                            const std::uint32_t tmin3 = memory.load32(Access::pos_tmin_3_r, cur + 0u);
                            adapter.compute_partial_bonus(tmin3);
                        } else {
                            adapter.set_full_bonus();
                        }
                    } else {
                        adapter.set_full_bonus();
                    }
                    const std::uint32_t sc = memory.load32(Access::pos_score_r, cur + 0x2cu);
                    memory.store32(Access::pos_score_w, cur + 0x2cu, adapter.add_score(sc));
                }
            }
        }
        cur = adapter.step_loop(cur);
        if (!adapter.loop_more()) break;
    }
    adapter.finish_loop();
    return Outcome::scored_positions;
}

} // namespace ai_object_callbacks_score_firing_positions_by_time
} // namespace halo2::native_ai_object_callbacks_score_firing_positions_by_time
