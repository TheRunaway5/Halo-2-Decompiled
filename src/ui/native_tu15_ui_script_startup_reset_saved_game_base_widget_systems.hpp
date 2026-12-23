#pragma once
// Pure native logic for saved-game base widget state reset (0x0023B844).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_saved_game_base_widget {

inline constexpr std::uint32_t kClearBufferDwords = 8u;

struct SavedGameBaseWidgetReset {
    std::uint32_t vtable;
    std::uint32_t slot_index;
    std::uint32_t flags_08;
    std::uint32_t flags_0c;
    std::uint32_t buffer_10[kClearBufferDwords];
    std::uint32_t flags_30;
    std::uint32_t flags_34;
};
static_assert(offsetof(SavedGameBaseWidgetReset, flags_08) == 0x8u);
static_assert(offsetof(SavedGameBaseWidgetReset, flags_0c) == 0xcu);
static_assert(offsetof(SavedGameBaseWidgetReset, buffer_10) == 0x10u);
static_assert(offsetof(SavedGameBaseWidgetReset, flags_30) == 0x30u);
static_assert(offsetof(SavedGameBaseWidgetReset, flags_34) == 0x34u);

namespace ui_script_startup_reset_saved_game_base_widget {

enum class Access : unsigned {
    flags_08_r,
    flags_08_w,
    flags_0c_r,
    flags_0c_w,
    buffer_zero_w,
    flags_30_r,
    flags_30_w,
    flags_34_r,
    flags_34_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t widget = control.enter();
    const std::uint32_t f08_addr = widget + std::uint32_t(offsetof(SavedGameBaseWidgetReset, flags_08));
    memory.store32(Access::flags_08_w, f08_addr, control.and_zero(memory.load32(Access::flags_08_r, f08_addr)));
    const std::uint32_t f0c_addr = widget + std::uint32_t(offsetof(SavedGameBaseWidgetReset, flags_0c));
    memory.store32(Access::flags_0c_w, f0c_addr, control.and_zero(memory.load32(Access::flags_0c_r, f0c_addr)));
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = control.prepare_buffer_clear(widget + std::uint32_t(offsetof(SavedGameBaseWidgetReset, buffer_10)));
    for (std::uint32_t left = kClearBufferDwords; left > 0u; --left) {
        memory.store32(Access::buffer_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    const std::uint32_t f30_addr = widget + std::uint32_t(offsetof(SavedGameBaseWidgetReset, flags_30));
    memory.store32(Access::flags_30_w, f30_addr, control.and_zero(memory.load32(Access::flags_30_r, f30_addr)));
    const std::uint32_t f34_addr = widget + std::uint32_t(offsetof(SavedGameBaseWidgetReset, flags_34));
    memory.store32(Access::flags_34_w, f34_addr, control.and_zero(memory.load32(Access::flags_34_r, f34_addr)));
    control.finish();
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_saved_game_base_widget
} // namespace halo2::native_ui_script_startup_reset_saved_game_base_widget
