#pragma once
// Pure native domain logic for AI cover crouch-bonus scoring callback (269CA0).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_cover_crouch_bonus {

inline constexpr std::uint32_t kConst46a10c = 0x46a10cu;
inline constexpr std::uint32_t kConst46a108 = 0x46a108u;
inline constexpr std::uint32_t kConst46a104 = 0x46a104u;
inline constexpr std::uint32_t kConst46a100 = 0x46a100u;

namespace ai_object_callbacks_score_cover_crouch_bonus {

enum class Access : unsigned {
    arg_ctx_r,
    ctx_flag618_r,
    arg_pos_r,
    ctx_crouch_null_r, const_null_hi_r, const_null_lo_r, ctx_score_r, ctx_score_w,
    pos_type_r,
    ctx_crouch_12_r,
    pos_reject_w, ctx_flag14_r, pos_clear_act_w,
    const_t1_hi_r, const_t1_lo_r,
    ctx_crouch_0_r, const_t0_hi_r, const_t0_lo_r,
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
    const bool active = adapter.is_nz_cl(f618);
    const std::uint32_t pos = memory.load32(Access::arg_pos_r, adapter.esp_off(0xcu));
    if (!active) {
        if (!adapter.is_nz_ecx(pos)) { adapter.finish_ret_one(); return Outcome::inactive_ctx; }
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_pos();
        return Outcome::inactive_ctx;
    }
    if (!adapter.is_nz_ecx(pos)) {
        const std::uint8_t cr = memory.load8(Access::ctx_crouch_null_r, ctx + 0x644u);
        const bool cr_nz = adapter.is_nz_cl(cr);
        adapter.set_xmm0(memory.load32(Access::const_null_hi_r, kConst46a10c));
        if (!cr_nz) adapter.set_xmm0(memory.load32(Access::const_null_lo_r, kConst46a108));
        const std::uint32_t cs = memory.load32(Access::ctx_score_r, ctx + 0x680u);
        memory.store32(Access::ctx_score_w, ctx + 0x680u, adapter.add_xmm0_to_xmm1(cs));
        adapter.finish_ret_one_early();
        return Outcome::null_pos_bonus;
    }
    const std::uint16_t pt = memory.load16(Access::pos_type_r, pos + 8u);
    if (adapter.type_is_zero_init_xmm0(pt)) {
        const std::uint8_t cr = memory.load8(Access::ctx_crouch_0_r, ctx + 0x644u);
        const bool cr_nz = adapter.is_nz_dl(cr);
        adapter.set_xmm0(memory.load32(Access::const_t0_hi_r, kConst46a10c));
        if (!cr_nz) adapter.set_xmm0(memory.load32(Access::const_t0_lo_r, kConst46a108));
    } else {
        const bool is_one = adapter.dec_edx_is_zero();
        const std::uint8_t cr = memory.load8(Access::ctx_crouch_12_r, ctx + 0x644u);
        if (is_one) {
            if (adapter.is_nz_dl(cr)) {
                adapter.set_xmm0(memory.load32(Access::const_t1_hi_r, kConst46a104));
            } else {
                adapter.set_xmm0(memory.load32(Access::const_t1_lo_r, kConst46a100));
            }
        } else {
            if (!adapter.is_nz_dl(cr)) {
                memory.store8(Access::pos_reject_w, pos + 0x4du, 1u);
                const std::uint8_t f14 = memory.load8(Access::ctx_flag14_r, ctx + 0x14u);
                if (!adapter.is_nz_dl(f14)) memory.store8(Access::pos_clear_act_w, pos + 0x4cu, 0u);
            }
        }
    }
    const std::uint32_t sc = memory.load32(Access::pos_score_r, pos + 0x54u);
    memory.store32(Access::pos_score_w, pos + 0x54u, adapter.add_xmm0_to_xmm1(sc));
    if (!adapter.is_nz_ecx(pos)) {
        adapter.finish_ret_one();
    } else {
        (void)memory.load8(Access::pos_act_ret_r, pos + 0x4cu);
        adapter.finish_ret_pos();
    }
    return Outcome::scored_pos;
}

} // namespace ai_object_callbacks_score_cover_crouch_bonus
} // namespace halo2::native_ai_object_callbacks_score_cover_crouch_bonus
