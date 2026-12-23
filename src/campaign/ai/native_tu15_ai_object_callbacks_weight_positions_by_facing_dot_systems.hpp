#pragma once
// Pure native domain logic for AI firing position facing-dot weighting (268810).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_weight_positions_by_facing_dot {

inline constexpr std::uint32_t kFiringPosStride = 0x78u;

namespace ai_object_callbacks_weight_positions_by_facing_dot {

enum class Access : unsigned {
    arg_ctx_r,
    ctx_flag_618_r,
    ctx_flag_54_r,
    ctx_flag_668_r,
    arg_count_r,
    arg_arr_r,
    pos_active_r,
    pos_ny_r, ctx_vy_r,
    ctx_vx_r, pos_nx_r,
    pos_nz_r, ctx_vz_r,
    pos_score_r,
    pos_score_w,
};

enum class Outcome : unsigned {
    skipped,
    weighted_positions,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(8u));
    if (!adapter.is_nz_al(memory.load8(Access::ctx_flag_618_r, ctx + 0x618u)) ||
        !adapter.is_nz_al(memory.load8(Access::ctx_flag_54_r, ctx + 0x54u)) ||
        !adapter.is_nz_al(memory.load8(Access::ctx_flag_668_r, ctx + 0x668u))) {
        adapter.finish_early();
        return Outcome::skipped;
    }
    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0xcu));
    if (!adapter.count_positive(cnt)) {
        adapter.finish_early();
        return Outcome::skipped;
    }
    const std::uint32_t arr = memory.load32(Access::arg_arr_r, adapter.esp_off(0x10u));
    std::uint32_t cur = adapter.init_loop(arr, cnt);
    for (;;) {
        const std::uint8_t act = memory.load8(Access::pos_active_r, cur + 0x14u);
        if (adapter.is_nz_bl(act)) {
            const std::uint32_t pny = memory.load32(Access::pos_ny_r, cur + 4u);
            const std::uint32_t cvy = memory.load32(Access::ctx_vy_r, ctx + 0x674u);
            const std::uint32_t cvx = memory.load32(Access::ctx_vx_r, ctx + 0x670u);
            const std::uint32_t pnx = memory.load32(Access::pos_nx_r, cur + 0u);
            const std::uint32_t pnz = memory.load32(Access::pos_nz_r, cur - 4u);
            const std::uint32_t cvz = memory.load32(Access::ctx_vz_r, ctx + 0x66cu);
            const std::uint32_t sc = memory.load32(Access::pos_score_r, cur + 0x1cu);
            const std::uint32_t out = adapter.fp_abs_dot_mul(pny, cvy, cvx, pnx, pnz, cvz, sc);
            memory.store32(Access::pos_score_w, cur + 0x1cu, out);
        }
        cur = adapter.step_loop(cur);
        if (!adapter.loop_more()) break;
    }
    adapter.finish_loop();
    return Outcome::weighted_positions;
}

} // namespace ai_object_callbacks_weight_positions_by_facing_dot
} // namespace halo2::native_ai_object_callbacks_weight_positions_by_facing_dot
