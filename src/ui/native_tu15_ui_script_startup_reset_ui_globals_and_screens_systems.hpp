#pragma once
// Pure native logic for UI globals & buffers reset for new map (0x001976FE).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_ui_globals_and_screens {

inline constexpr std::uint32_t kUiFlagsBlockPtrAddr = 0x51df98u;
inline constexpr std::uint32_t kUiPauseFlagAAddr = 0x4fadb0u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kDialogStatePtrAddr = 0x50eeccu;
inline constexpr std::uint32_t kToastBufferPtrAddr = 0x50eed0u;
inline constexpr std::uint32_t kAlertBufferPtrAddr = 0x52be3cu;
inline constexpr std::uint32_t kUiGlobalsTagAddr = 0x51df94u;
inline constexpr std::uint32_t kUiGlobalsTagIndex = 6u;
inline constexpr std::uint32_t kResolveGlobalUiTagTarget = 0x1410f5u;
inline constexpr std::uint32_t kResetUiScreenStateTarget = 0x13bc32u;
inline constexpr std::uint32_t kDialogClearDwords = 0x4eau;
inline constexpr std::uint32_t kToastClearDwords = 0x30u;
inline constexpr std::uint32_t kAlertClearDwords = 0x2f2u;
inline constexpr std::uint32_t kInvalidDword = 0xffffffffu;

struct UiFlagsTriplet {
    std::uint8_t enabled;
    std::uint8_t paused;
    std::uint8_t active;
};
static_assert(offsetof(UiFlagsTriplet, enabled) == 0x0u);
static_assert(offsetof(UiFlagsTriplet, paused) == 0x1u);
static_assert(offsetof(UiFlagsTriplet, active) == 0x2u);

struct TagInstanceSlot {
    std::uint32_t group_tag;
    std::uint32_t datum_id;
    std::uint32_t data_ptr;
    std::uint32_t size;
};
static_assert(offsetof(TagInstanceSlot, data_ptr) == 0x8u);
static_assert(sizeof(TagInstanceSlot) == 0x10u);

namespace ui_script_startup_reset_ui_globals_and_screens {

enum class Access : unsigned {
    flags_ptr_r,
    pause_flag_r,
    flags_zero_w2,
    flags_zero_w1,
    flags_enabled_w,
    flags_paused_w,
    flags_active_w,
    tag_instances_ptr_r,
    dialog_ptr_r,
    tag_data_ptr_r,
    ui_globals_tag_w,
    dialog_zero_w,
    toast_ptr_r,
    toast_fill_w,
    alert_ptr_r,
    alert_zero_w,
};

enum class Outcome : unsigned {
    pause_zero_forward,
    pause_nonzero_forward,
    pause_zero_backward,
    pause_nonzero_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t flags_ptr = memory.load32(Access::flags_ptr_r, kUiFlagsBlockPtrAddr);
    control.enter();
    const std::uint32_t pause_byte = memory.load8(Access::pause_flag_r, kUiPauseFlagAAddr);
    const bool pause_zero = control.compare_pause_zero(pause_byte);
    const bool backward = control.direction_backward();
    const std::uint32_t step4 = backward ? 0xfffffffcu : 4u;
    const std::uint32_t step2 = backward ? 0xfffffffeu : 2u;
    const std::uint32_t step1 = backward ? 0xffffffffu : 1u;

    std::uint32_t dst = control.set_edi_return(flags_ptr);
    memory.store16(Access::flags_zero_w2, dst, 0u); dst += step2; control.set_edi(dst);
    memory.store8(Access::flags_zero_w1, dst, 0u); dst += step1; control.set_edi(dst);
    const std::uint32_t enabled_byte = control.materialize_enabled_byte();
    memory.store8(Access::flags_enabled_w, flags_ptr + std::uint32_t(offsetof(UiFlagsTriplet, enabled)), enabled_byte);
    memory.store8(Access::flags_paused_w, flags_ptr + std::uint32_t(offsetof(UiFlagsTriplet, paused)), 0u);
    memory.store8(Access::flags_active_w, flags_ptr + std::uint32_t(offsetof(UiFlagsTriplet, active)), 1u);

    const std::uint32_t tag_datum = control.call_resolve_ui_tag();
    const std::uint32_t tag_instances = memory.load32(Access::tag_instances_ptr_r, kTagInstancesPtrAddr);
    const std::uint32_t dialog_ptr = memory.load32(Access::dialog_ptr_r, kDialogStatePtrAddr);
    const std::uint32_t entry_off = control.compute_tag_slot_offset(tag_datum);
    const std::uint32_t tag_data = memory.load32(
        Access::tag_data_ptr_r, tag_instances + entry_off + std::uint32_t(offsetof(TagInstanceSlot, data_ptr)));
    memory.store32(Access::ui_globals_tag_w, kUiGlobalsTagAddr, tag_data);

    control.prepare_dialog_clear();
    dst = dialog_ptr;
    for (std::uint32_t left = kDialogClearDwords; left > 0u; --left) {
        memory.store32(Access::dialog_zero_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }

    const std::uint32_t toast_ptr = memory.load32(Access::toast_ptr_r, kToastBufferPtrAddr);
    control.prepare_toast_fill();
    dst = toast_ptr;
    for (std::uint32_t left = kToastClearDwords; left > 0u; --left) {
        memory.store32(Access::toast_fill_w, dst, kInvalidDword);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }

    const std::uint32_t alert_ptr = memory.load32(Access::alert_ptr_r, kAlertBufferPtrAddr);
    control.prepare_alert_clear();
    dst = alert_ptr;
    for (std::uint32_t left = kAlertClearDwords; left > 0u; --left) {
        memory.store32(Access::alert_zero_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }

    control.tail_call_reset_screen_state();
    if (pause_zero) return backward ? Outcome::pause_zero_backward : Outcome::pause_zero_forward;
    return backward ? Outcome::pause_nonzero_backward : Outcome::pause_nonzero_forward;
}

} // namespace ui_script_startup_reset_ui_globals_and_screens
} // namespace halo2::native_ui_script_startup_reset_ui_globals_and_screens
