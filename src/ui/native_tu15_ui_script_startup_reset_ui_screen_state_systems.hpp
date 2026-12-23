#pragma once
// Pure native logic for UI screen runtime state reset (0x0013BC32).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_ui_screen_state {

inline constexpr std::uint32_t kScreenStatePtrAddr = 0x51df4cu;
inline constexpr std::uint32_t kDefaultFadeDurationAddr = 0x46a0d0u;
inline constexpr std::uint32_t kDefaultChannelScaleAddr = 0x46a0dcu;
inline constexpr std::uint32_t kResetCameraTransitionTarget = 0x231048u;
inline constexpr std::uint32_t kResetAllSlotsTarget = 0x13d710u;
inline constexpr std::uint32_t kStateClearDwords = 0x79u;
inline constexpr std::uint32_t kChannelCount = 4u;
inline constexpr std::uint32_t kChannelStrideBytes = 0x6cu;
inline constexpr std::uint32_t kChannelTailClearDwords = 6u;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;

struct UiChannelSlot {
    std::uint32_t scale_a;
    std::uint32_t scale_b;
    std::uint32_t owner_id;
    std::uint8_t mid_fields[0x44];
    std::uint32_t tail_ids[kChannelTailClearDwords];
    std::uint32_t trailing_68;
};
static_assert(offsetof(UiChannelSlot, scale_a) == 0x0u);
static_assert(offsetof(UiChannelSlot, scale_b) == 0x4u);
static_assert(offsetof(UiChannelSlot, owner_id) == 0x8u);
static_assert(offsetof(UiChannelSlot, tail_ids) == 0x50u);
static_assert(sizeof(UiChannelSlot) == kChannelStrideBytes);

struct UiScreenRuntimeState {
    UiChannelSlot channels[kChannelCount];
    std::uint8_t reserved_1b0[4];
    std::uint32_t active_overlay_id;
    std::uint8_t reserved_1b8[8];
    std::uint32_t fade_slots[4];
    std::uint16_t transition_tag;
    std::uint8_t flag_1d2;
    std::uint8_t flag_1d3;
    std::uint8_t flag_1d4;
    std::uint8_t pad_1d5[3];
    std::uint32_t fade_a;
    std::uint32_t fade_b;
    std::uint32_t fade_c;
};
static_assert(offsetof(UiScreenRuntimeState, active_overlay_id) == 0x1b4u);
static_assert(offsetof(UiScreenRuntimeState, fade_slots) == 0x1c0u);
static_assert(offsetof(UiScreenRuntimeState, transition_tag) == 0x1d0u);
static_assert(offsetof(UiScreenRuntimeState, flag_1d2) == 0x1d2u);
static_assert(offsetof(UiScreenRuntimeState, flag_1d3) == 0x1d3u);
static_assert(offsetof(UiScreenRuntimeState, flag_1d4) == 0x1d4u);
static_assert(offsetof(UiScreenRuntimeState, fade_a) == 0x1d8u);
static_assert(offsetof(UiScreenRuntimeState, fade_b) == 0x1dcu);
static_assert(offsetof(UiScreenRuntimeState, fade_c) == 0x1e0u);

namespace ui_script_startup_reset_ui_screen_state {

enum class Access : unsigned {
    state_ptr_r,
    fade_const_r,
    state_zero_w,
    fade_a_w,
    fade_b_w,
    fade_c_w,
    scale_const_r,
    active_overlay_w,
    transition_tag_w,
    flag_1d2_w,
    flag_1d4_w,
    flag_1d3_w,
    channel_tail_w,
    channel_scale_a_w,
    channel_scale_b_w,
    channel_owner_w,
    fade_slot_0_w,
    fade_slot_1_w,
    fade_slot_2_w,
    fade_slot_3_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t state = memory.load32(Access::state_ptr_r, kScreenStatePtrAddr);
    const std::uint32_t fade_bits = memory.load32(Access::fade_const_r, kDefaultFadeDurationAddr);
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    control.prepare_state_clear(state);
    std::uint32_t dst = state;
    for (std::uint32_t left = kStateClearDwords; left > 0u; --left) {
        memory.store32(Access::state_zero_w, dst, 0u);
        dst += step;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store32(Access::fade_a_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, fade_a)), fade_bits);
    memory.store32(Access::fade_b_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, fade_b)), fade_bits);
    const std::uint32_t zero_float = control.zero_xmm_and_mark_invalid();
    memory.store32(Access::fade_c_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, fade_c)), zero_float);
    const std::uint32_t scale_bits = memory.load32(Access::scale_const_r, kDefaultChannelScaleAddr);
    memory.store32(Access::active_overlay_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, active_overlay_id)), kInvalidIndex);
    memory.store16(Access::transition_tag_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, transition_tag)), 0xffffu);
    memory.store8(Access::flag_1d2_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, flag_1d2)), 1u);
    memory.store8(Access::flag_1d4_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, flag_1d4)), 1u);
    memory.store8(Access::flag_1d3_w, state + std::uint32_t(offsetof(UiScreenRuntimeState, flag_1d3)), 1u);
    std::uint32_t cursor = control.begin_channels(state);
    do {
        std::uint32_t tail = control.prepare_channel_tail(cursor);
        for (std::uint32_t left = kChannelTailClearDwords; left > 0u; --left) {
            memory.store32(Access::channel_tail_w, tail, kInvalidIndex);
            tail += step;
            control.step_rep_stosd(tail, left - 1u);
        }
        memory.store32(Access::channel_scale_a_w, cursor - 4u, scale_bits);
        memory.store32(Access::channel_scale_b_w, cursor, scale_bits);
        memory.store32(Access::channel_owner_w, cursor + 4u, kInvalidIndex);
    } while (control.advance_channel(cursor));
    std::uint32_t fade_dst = control.begin_fade_slots(state);
    memory.store32(Access::fade_slot_0_w, fade_dst, 0u); fade_dst += step; control.set_edi(fade_dst);
    memory.store32(Access::fade_slot_1_w, fade_dst, 0u); fade_dst += step; control.set_edi(fade_dst);
    memory.store32(Access::fade_slot_2_w, fade_dst, 0u); fade_dst += step; control.set_edi(fade_dst);
    memory.store32(Access::fade_slot_3_w, fade_dst, 0u); fade_dst += step; control.set_edi(fade_dst);
    control.call_camera_reset_and_tail_slots();
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_ui_screen_state
} // namespace halo2::native_ui_script_startup_reset_ui_screen_state
