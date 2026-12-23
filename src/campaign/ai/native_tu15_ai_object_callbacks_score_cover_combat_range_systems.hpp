#pragma once
// Pure native domain logic for AI cover combat-range scoring callback (269BF0).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_cover_combat_range {

inline constexpr std::uint32_t kConst46a118 = 0x46a118u;
inline constexpr std::uint32_t kConst46a114 = 0x46a114u;
inline constexpr std::uint32_t kConst46a110 = 0x46a110u;

namespace ai_object_callbacks_score_cover_combat_range {

enum class Access : unsigned {
    arg_ctx_r,
    ctx_flag618_r,
    arg_pos_r,
    ctx_score_r, ctx_bonus_r, ctx_score_w,
    pos_type_r,
    ctx_range_r, range_sub_r, pos_dsq_r,
    pos_reject_w, ctx_flag14_r, pos_clear_act_w,
    bonus_type1_r, bonus_type0_r,
    pos_score_r, pos_score_w,
    pos_act_ret_r,
};

enum class Outcome : unsigned {
    inactive_ctx,
    null_pos_bonus,
    scored_pos,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(8u));
    const std::uint8_t f618 = memory.load8(Access::ctx_flag618_r, ctx + 0x618u);
    const bool active = adapter.is_nz_al(f618);
    const std::uint32_t pos = memory.load32(Access::arg_pos_r, adapter.esp_off(0xcu));
    if (!active) {
        if (!adapter.is_nz_eax(pos)) { adapter.finish_ret_one(); return Outcome::inactive_ctx; }
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_pos();
        return Outcome::inactive_ctx;
    }
    if (!adapter.is_nz_eax(pos)) {
        const std::uint32_t cs = memory.load32(Access::ctx_score_r, ctx + 0x680u);
        const std::uint32_t cb = memory.load32(Access::ctx_bonus_r, kConst46a118);
        memory.store32(Access::ctx_score_w, ctx + 0x680u, adapter.add_f32_xmm0(cs, cb));
        adapter.finish_ret_one_early();
        return Outcome::null_pos_bonus;
    }
    const std::uint16_t pt = memory.load16(Access::pos_type_r, pos + 8u);
    const int k = adapter.classify_type(pt);
    if (k == 0) {
        adapter.set_xmm1(memory.load32(Access::bonus_type0_r, kConst46a118));
    } else if (k == 1) {
        adapter.set_xmm1(memory.load32(Access::bonus_type1_r, kConst46a110));
    } else {
        const std::uint32_t rng = memory.load32(Access::ctx_range_r, ctx + 0x61cu);
        const std::uint32_t sub = memory.load32(Access::range_sub_r, kConst46a114);
        bool reject = !adapter.diff_gt_zero(rng, sub);
        if (!reject) {
            const std::uint32_t dsq = memory.load32(Access::pos_dsq_r, pos + 0x30u);
            reject = adapter.dsq_gt_sq(dsq);
        }
        if (reject) {
            memory.store8(Access::pos_reject_w, pos + 0x4du, 1u);
            const std::uint8_t f14 = memory.load8(Access::ctx_flag14_r, ctx + 0x14u);
            if (!adapter.is_nz_cl(f14)) memory.store8(Access::pos_clear_act_w, pos + 0x4cu, 0u);
        }
    }
    const std::uint32_t sc = memory.load32(Access::pos_score_r, pos + 0x54u);
    memory.store32(Access::pos_score_w, pos + 0x54u, adapter.add_xmm1_to_sc(sc));
    if (!adapter.is_nz_eax(pos)) {
        adapter.finish_ret_one();
    } else {
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_pos();
    }
    return Outcome::scored_pos;
}

} // namespace ai_object_callbacks_score_cover_combat_range
} // namespace halo2::native_ai_object_callbacks_score_cover_combat_range
