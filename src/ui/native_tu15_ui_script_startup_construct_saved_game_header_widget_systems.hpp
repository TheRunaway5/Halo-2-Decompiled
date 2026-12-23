#pragma once
// Pure native logic for saved-game header widget constructor (0x0023B649).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_construct_saved_game_header_widget {

inline constexpr std::uint32_t kBaseWidgetCtorTarget = 0x23b823u;
inline constexpr std::uint32_t kHeaderWidgetVtable = 0x465c14u;
inline constexpr std::uint32_t kDefaultTimeoutMs = 0xfau;
inline constexpr std::uint32_t kPayloadDwordCount = 0xau;
inline constexpr std::uint32_t kInvalidFlag = 0xffffffffu;

struct SavedGameHeaderWidget {
    std::uint32_t vtable;
    std::uint8_t base_fields[0x34];
    std::uint32_t payload[kPayloadDwordCount];
    std::uint32_t timeout_ms;
    std::uint32_t status_flags;
};
static_assert(offsetof(SavedGameHeaderWidget, vtable) == 0x0u);
static_assert(offsetof(SavedGameHeaderWidget, payload) == 0x38u);
static_assert(offsetof(SavedGameHeaderWidget, timeout_ms) == 0x60u);
static_assert(offsetof(SavedGameHeaderWidget, status_flags) == 0x64u);

namespace ui_script_startup_construct_saved_game_header_widget {

enum class Access : unsigned {
    status_flags_r,
    status_flags_w,
    vtable_w,
    timeout_w,
    payload_zero_w,
};

enum class Outcome : unsigned {
    constructed_forward,
    constructed_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.enter_and_construct_base();
    const std::uint32_t flags_addr = widget + std::uint32_t(offsetof(SavedGameHeaderWidget, status_flags));
    const std::uint32_t prev = memory.load32(Access::status_flags_r, flags_addr);
    memory.store32(Access::status_flags_w, flags_addr, control.or_invalid(prev));
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = control.prepare_payload_clear(widget + std::uint32_t(offsetof(SavedGameHeaderWidget, payload)));
    memory.store32(Access::vtable_w, widget, kHeaderWidgetVtable);
    memory.store32(Access::timeout_w, widget + std::uint32_t(offsetof(SavedGameHeaderWidget, timeout_ms)), kDefaultTimeoutMs);
    for (std::uint32_t left = kPayloadDwordCount; left > 0u; --left) {
        memory.store32(Access::payload_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    control.finish(widget);
    return backward ? Outcome::constructed_backward : Outcome::constructed_forward;
}

} // namespace ui_script_startup_construct_saved_game_header_widget
} // namespace halo2::native_ui_script_startup_construct_saved_game_header_widget
