#pragma once
// Pure native domain logic for AI cover stance jump-table scoring callback (269A60).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_cover_stance_table {

inline constexpr std::uint32_t kJumpTableARoot = 0x269b34u;
inline constexpr std::uint32_t kJumpTableBRoot = 0x269b48u;
inline constexpr std::uint32_t kConst46a108 = 0x46a108u;
inline constexpr std::uint32_t kConst46a128 = 0x46a128u;
inline constexpr std::uint32_t kConst46a10c = 0x46a10cu;
inline constexpr std::uint32_t kConst46a124 = 0x46a124u;
inline constexpr std::uint32_t kConst46a110 = 0x46a110u;
inline constexpr std::uint32_t kConst46a120 = 0x46a120u;

namespace ai_object_callbacks_score_cover_stance_table {

enum class Access : unsigned {
    arg_ctx_r,
    ctx_flag618_r,
    arg_pos_r,
    ctx_score_r, ctx_bonus_r, ctx_score_w,
    pos_flag58_r,
    pos_stance_a_r, jtbl_a_r,
    const_ab1_r, const_abb_r, const_ac5_r,
    pos_stance_b_r, jtbl_b_r,
    const_adf_r, const_ae9_r, const_af3_r,
    pos_ptr0_r, ptr0_flags_r,
    pos_reject_w, ctx_flag14_r, pos_clear_act_w,
    pos_score_r, pos_score_w,
    pos_act_ret_r,
};

enum class Outcome : unsigned {
    inactive_ctx,
    null_pos_bonus,
    table_a_scored,
    table_b_scored,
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
        const std::uint32_t cb = memory.load32(Access::ctx_bonus_r, kConst46a108);
        memory.store32(Access::ctx_score_w, ctx + 0x680u, adapter.add_f32_xmm0(cs, cb));
        adapter.finish_ret_one_early();
        return Outcome::null_pos_bonus;
    }
    const std::uint8_t f58 = memory.load8(Access::pos_flag58_r, pos + 0x58u);
    const bool use_a = adapter.test_dl_and_zero_xmm0(f58);
    if (use_a) {
        const std::uint16_t st = memory.load16(Access::pos_stance_a_r, pos + 8u);
        const std::uint32_t idx = adapter.sign_extend_ecx_cmp4(st);
        if (adapter.flags_le4()) {
            const std::uint32_t raw = memory.load32(Access::jtbl_a_r, kJumpTableARoot + idx * 4u);
            switch (adapter.canonical_branch_target(raw)) {
            case 0x269ab1u: adapter.set_xmm0(memory.load32(Access::const_ab1_r, kConst46a108)); break;
            case 0x269abbu: adapter.set_xmm0(memory.load32(Access::const_abb_r, kConst46a128)); break;
            case 0x269ac5u: adapter.set_xmm0(memory.load32(Access::const_ac5_r, kConst46a10c)); break;
            case 0x269adfu: adapter.set_xmm0(memory.load32(Access::const_adf_r, kConst46a124)); break;
            default: adapter.throw_invalid_branch();
            }
        }
    } else {
        const std::uint16_t st = memory.load16(Access::pos_stance_b_r, pos + 8u);
        const std::uint32_t idx = adapter.sign_extend_edx_cmp4(st);
        if (adapter.flags_le4()) {
            const std::uint32_t raw = memory.load32(Access::jtbl_b_r, kJumpTableBRoot + idx * 4u);
            bool do_reject = false;
            switch (adapter.canonical_branch_target(raw)) {
            case 0x269adfu: adapter.set_xmm0(memory.load32(Access::const_adf_r, kConst46a124)); break;
            case 0x269ae9u: adapter.set_xmm0(memory.load32(Access::const_ae9_r, kConst46a110)); break;
            case 0x269af3u: adapter.set_xmm0(memory.load32(Access::const_af3_r, kConst46a120)); break;
            case 0x269afdu: {
                const std::uint32_t p0 = memory.load32(Access::pos_ptr0_r, pos + 0u);
                const std::uint8_t fl = memory.load8(Access::ptr0_flags_r, p0 + 0xeu);
                if (!adapter.bit4_set(fl)) do_reject = true;
                break;
            }
            case 0x269b05u: do_reject = true; break;
            default: adapter.throw_invalid_branch();
            }
            if (do_reject) {
                memory.store8(Access::pos_reject_w, pos + 0x4du, 1u);
                const std::uint8_t f14 = memory.load8(Access::ctx_flag14_r, ctx + 0x14u);
                if (!adapter.is_nz_dl(f14)) {
                    memory.store8(Access::pos_clear_act_w, pos + 0x4cu, 0u);
                }
            }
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
    return use_a ? Outcome::table_a_scored : Outcome::table_b_scored;
}

} // namespace ai_object_callbacks_score_cover_stance_table
} // namespace halo2::native_ai_object_callbacks_score_cover_stance_table
