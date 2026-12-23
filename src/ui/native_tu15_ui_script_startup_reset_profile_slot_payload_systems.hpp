#pragma once
// Pure native logic for resetting profile slot payload buffers (0x00193BC3).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_profile_slot_payload {

inline constexpr std::uint32_t kProfileTableBaseAddr = 0x55d770u;
inline constexpr std::uint32_t kProfileStrideBytes = 0xc74u;
inline constexpr std::uint32_t kPayloadFlagClearMask = 0xffffffdfu;
inline constexpr std::uint32_t kReleaseCustomBitmapsTarget = 0x193b22u;
inline constexpr std::uint32_t kStackCleanupBytes = 4u;

struct ProfilePayloadLayout {
    std::uint32_t flags_00;
    std::uint8_t header_04[0x1c];
    std::uint32_t default_copy_src[0x10];
    std::uint8_t mid_60[0x1a4];
    std::uint32_t field_204;
    std::uint8_t mid_208[0x264];
    std::uint8_t byte_46c;
    std::uint8_t byte_46d;
    std::uint16_t pad_46e;
    std::uint32_t block_470[0x1c];
    std::uint32_t block_4e0[0x1a8];
    std::uint16_t tail_b80;
    std::uint32_t block_b82_aligned[0x24];
};
static_assert(offsetof(ProfilePayloadLayout, flags_00) == 0x0u);
static_assert(offsetof(ProfilePayloadLayout, default_copy_src) == 0x20u);
static_assert(offsetof(ProfilePayloadLayout, field_204) == 0x204u);
static_assert(offsetof(ProfilePayloadLayout, byte_46c) == 0x46cu);
static_assert(offsetof(ProfilePayloadLayout, byte_46d) == 0x46du);
static_assert(offsetof(ProfilePayloadLayout, block_470) == 0x470u);
static_assert(offsetof(ProfilePayloadLayout, block_4e0) == 0x4e0u);

namespace ui_script_startup_reset_profile_slot_payload {

enum class Access : unsigned {
    slot_arg_r,
    flags_rmw_r,
    flags_rmw_w,
    field_204_w,
    byte_46c_w,
    byte_46d_w,
    block_470_w,
    block_4e0_w,
    tail_4e0_w,
    block_b82_w,
    tail_b82_w,
    slot_arg2_r,
    byte_c65_w,
    word_c5c_w,
    byte_c64_w,
    word_c66_w,
    word_c6a_w,
    copy_src_r,
    copy_dst_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter();
    const std::uint32_t idx = memory.load32(Access::slot_arg_r, control.stack_ptr() + 0xcu);
    const std::uint32_t slot = control.resolve_slot(idx);
    const std::uint32_t old_flags = memory.load32(Access::flags_rmw_r, slot);
    memory.store32(Access::flags_rmw_w, slot, control.clear_payload_flag(old_flags));
    control.prepare_zero_regs();
    memory.store32(Access::field_204_w, slot + 0x204u, 0u);
    memory.store8(Access::byte_46c_w, slot + 0x46cu, 0u);
    memory.store8(Access::byte_46d_w, slot + 0x46du, 0u);
    const bool backward = control.direction_backward();
    const std::uint32_t step4 = backward ? 0xfffffffcu : 4u;
    const std::uint32_t step2 = backward ? 0xfffffffeu : 2u;

    std::uint32_t dst = control.begin_470_clear(slot + 0x470u);
    for (std::uint32_t left = 0x1cu; left > 0u; --left) {
        memory.store32(Access::block_470_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    dst = control.begin_4e0_clear(slot + 0x4e0u);
    for (std::uint32_t left = 0x1a8u; left > 0u; --left) {
        memory.store32(Access::block_4e0_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store16(Access::tail_4e0_w, dst, 0u); dst += step2; control.set_edi(dst);

    dst = control.begin_b82_clear(slot + 0xb82u);
    for (std::uint32_t left = 0x24u; left > 0u; --left) {
        memory.store32(Access::block_b82_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store16(Access::tail_b82_w, dst, 0u); dst += step2; control.set_edi(dst);

    (void)memory.load32(Access::slot_arg2_r, control.stack_ptr() + 0x14u);
    control.call_release_bitmaps();
    memory.store8(Access::byte_c65_w, slot + 0xc65u, 0u);
    dst = control.begin_c5c(slot + 0xc5cu);
    memory.store32(Access::word_c5c_w, dst, 0u); dst += step4; control.set_edi(dst);
    memory.store8(Access::byte_c64_w, slot + 0xc64u, 0u);
    dst = control.set_c66(slot + 0xc66u);
    memory.store32(Access::word_c66_w, dst, 0u); dst += step4; control.set_edi(dst);
    control.push_copy_count();
    memory.store32(Access::word_c6a_w, dst, 0u); dst += step4; control.set_edi(dst);

    std::uint32_t src = slot + 0x20u;
    dst = slot + 0xc1cu;
    control.prepare_copy(src, dst);
    for (std::uint32_t left = 0x10u; left > 0u; --left) {
        const std::uint32_t word = memory.load32(Access::copy_src_r, src);
        memory.store32(Access::copy_dst_w, dst, word);
        src += step4;
        dst += step4;
        control.step_rep_movsd(src, dst, left - 1u);
    }
    control.finish();
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_profile_slot_payload
} // namespace halo2::native_ui_script_startup_reset_profile_slot_payload
