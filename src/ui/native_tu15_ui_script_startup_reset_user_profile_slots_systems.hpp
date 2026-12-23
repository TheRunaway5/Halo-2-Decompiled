#pragma once
// Pure native logic for user profile slots reset loop (0x00192380).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_user_profile_slots {

inline constexpr std::uint32_t kProfileTableBaseAddr = 0x55d770u;
inline constexpr std::uint32_t kProfileTableClearDwords = 0xc86u;
inline constexpr std::uint32_t kProfileStrideBytes = 0xc74u;
inline constexpr std::uint32_t kProfilesDirtyFlagAddr = 0x560984u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kResetPlayerUiTableTarget = 0x59670u;
inline constexpr std::uint32_t kResetProfileRuntimeTarget = 0x193b63u;
inline constexpr std::uint32_t kNextControllerSlotTarget = 0x19307au;
inline constexpr std::uint32_t kInitSavedGameStreamsTarget = 0x19e0abu;

struct UserProfileSlot {
    std::uint32_t flags_00;
    std::uint32_t handle_04;
    std::uint8_t body[0xc0c];
    std::uint32_t bitmap_handle_a;
    std::uint32_t bitmap_handle_b;
    std::uint8_t tail[kProfileStrideBytes - 0xc1cu];
};
static_assert(offsetof(UserProfileSlot, handle_04) == 0x4u);
static_assert(offsetof(UserProfileSlot, bitmap_handle_a) == 0xc14u);
static_assert(offsetof(UserProfileSlot, bitmap_handle_b) == 0xc18u);
static_assert(sizeof(UserProfileSlot) == kProfileStrideBytes);

namespace ui_script_startup_reset_user_profile_slots {

enum class Access : unsigned {
    table_zero_w,
    handle_04_w,
    bitmap_a_w,
    bitmap_b_w,
    dirty_flag_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter_and_prepare_clear();
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = kProfileTableBaseAddr;
    for (std::uint32_t left = kProfileTableClearDwords; left > 0u; --left) {
        memory.store32(Access::table_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    std::uint32_t slot = control.begin_slot_loop();
    do {
        const std::uint32_t entry = control.compute_slot_addr(slot);
        memory.store32(Access::handle_04_w, entry + std::uint32_t(offsetof(UserProfileSlot, handle_04)), kInvalidHandle);
        memory.store32(Access::bitmap_a_w, entry + std::uint32_t(offsetof(UserProfileSlot, bitmap_handle_a)), kInvalidHandle);
        memory.store32(Access::bitmap_b_w, entry + std::uint32_t(offsetof(UserProfileSlot, bitmap_handle_b)), kInvalidHandle);
        control.call_slot_resets(slot);
    } while (control.next_slot_and_continue(slot));
    control.pop_loop_regs();
    memory.store8(Access::dirty_flag_w, kProfilesDirtyFlagAddr, 0u);
    control.tail_call_init_streams();
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_user_profile_slots
} // namespace halo2::native_ui_script_startup_reset_user_profile_slots
