#pragma once
// Pure native domain logic for AI cover height jump-table scoring callback (269B60).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_cover_height_table {

inline constexpr std::uint32_t kJumpTableRoot = 0x269bd8u;
inline constexpr std::uint32_t kConst46a110 = 0x46a110u;
inline constexpr std::uint32_t kConst46a11c = 0x46a11cu;

namespace ai_object_callbacks_score_cover_height_table {

enum class Access : unsigned {
    arg_ctx_r,
    ctx_flag618_r,
    arg_pos_r,
    ctx_score_r, ctx_bonus_r, ctx_score_w,
    pos_height_r,
    jtbl_r,
    const_ba6_r,
    const_bb0_r,
    pos_score_r,
    pos_score_w,
    pos_act_ret_r,
};

enum class Outcome : unsigned {
    inactive_ctx,
    null_pos_bonus,
    table_scored,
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
        const std::uint32_t cb = memory.load32(Access::ctx_bonus_r, kConst46a110);
        memory.store32(Access::ctx_score_w, ctx + 0x680u, adapter.add_f32_xmm0(cs, cb));
        adapter.finish_ret_one_early();
        return Outcome::null_pos_bonus;
    }
    const std::uint16_t ht = memory.load16(Access::pos_height_r, pos + 8u);
    const std::uint32_t idx = adapter.sign_extend_cmp4_zero_xmm0(ht);
    if (adapter.flags_le4()) {
        const std::uint32_t raw = memory.load32(Access::jtbl_r, kJumpTableRoot + idx * 4u);
        switch (adapter.canonical_branch_target(raw)) {
        case 0x269ba6u: adapter.set_xmm0(memory.load32(Access::const_ba6_r, kConst46a11c)); break;
        case 0x269bb0u: adapter.set_xmm0(memory.load32(Access::const_bb0_r, kConst46a110)); break;
        case 0x269bb8u: break;
        default: adapter.throw_invalid_branch();
        }
    }
    const std::uint32_t sc = memory.load32(Access::pos_score_r, pos + 0x54u);
    memory.store32(Access::pos_score_w, pos + 0x54u, adapter.add_xmm0_to_xmm1(sc));
    if (!adapter.is_nz_eax(pos)) {
        adapter.finish_ret_one();
    } else {
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_pos();
    }
    return Outcome::table_scored;
}

} // namespace ai_object_callbacks_score_cover_height_table
} // namespace halo2::native_ai_object_callbacks_score_cover_height_table
