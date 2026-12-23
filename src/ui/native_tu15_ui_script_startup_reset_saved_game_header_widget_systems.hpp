#pragma once
// Pure native logic for saved-game header widget reset (0x0023B670).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_saved_game_header_widget {

inline constexpr std::uint32_t kResetBaseWidgetTarget = 0x23b844u;
inline constexpr std::uint32_t kPayloadDwordCount = 0xau;
inline constexpr std::uint32_t kInvalidFlag = 0xffffffffu;

struct SavedGameHeaderResetView {
    std::uint8_t base_fields[0x38];
    std::uint32_t payload[kPayloadDwordCount];
    std::uint32_t timeout_ms;
    std::uint32_t status_flags;
};
static_assert(offsetof(SavedGameHeaderResetView, payload) == 0x38u);
static_assert(offsetof(SavedGameHeaderResetView, status_flags) == 0x64u);

namespace ui_script_startup_reset_saved_game_header_widget {

enum class Access : unsigned {
    payload_zero_w,
    status_flags_r,
    status_flags_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.enter_and_prepare();
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = widget + std::uint32_t(offsetof(SavedGameHeaderResetView, payload));
    for (std::uint32_t left = kPayloadDwordCount; left > 0u; --left) {
        memory.store32(Access::payload_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    const std::uint32_t flags_addr = widget + std::uint32_t(offsetof(SavedGameHeaderResetView, status_flags));
    const std::uint32_t prev = memory.load32(Access::status_flags_r, flags_addr);
    memory.store32(Access::status_flags_w, flags_addr, control.or_invalid(prev));
    control.tail_call_reset_base(widget);
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_saved_game_header_widget
} // namespace halo2::native_ui_script_startup_reset_saved_game_header_widget
