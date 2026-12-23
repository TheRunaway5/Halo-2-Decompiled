#pragma once
// Pure native domain logic for AI firing position openness scoring (268A70).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_positions_by_openness {

inline constexpr std::uint32_t kOpenScaleAddr = 0x46a12cu;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kWeightConstAddr = 0x46a128u;
inline constexpr std::uint32_t kFiringPosStride = 0x78u;

namespace ai_object_callbacks_score_positions_by_openness {

enum class Access : unsigned {
    arg_count_r,
    arg_arr_r,
    open_scale_r,
    one_const_r,
    weight_const_r,
    pos_active_r,
    pos_open_r,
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
        adapter.finish();
        return Outcome::empty_count;
    }
    const std::uint32_t arr = memory.load32(Access::arg_arr_r, adapter.esp_off(0x10u));
    const std::uint32_t sc = memory.load32(Access::open_scale_r, kOpenScaleAddr);
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
    const std::uint32_t wt = memory.load32(Access::weight_const_r, kWeightConstAddr);
    std::uint32_t cur = adapter.init_loop(arr, sc, one, wt, cnt);
    for (;;) {
        const std::uint8_t act = memory.load8(Access::pos_active_r, cur - 8u);
        if (adapter.is_nz_dl(act)) {
            const std::uint32_t op = memory.load32(Access::pos_open_r, cur - 0x2cu);
            const std::uint32_t prev = memory.load32(Access::pos_score_r, cur + 0u);
            memory.store32(Access::pos_score_w, cur + 0u, adapter.score_and_add(op, prev));
        }
        cur = adapter.step_loop(cur);
        if (!adapter.loop_more()) break;
    }
    adapter.finish();
    return Outcome::scored_positions;
}

} // namespace ai_object_callbacks_score_positions_by_openness
} // namespace halo2::native_ai_object_callbacks_score_positions_by_openness
