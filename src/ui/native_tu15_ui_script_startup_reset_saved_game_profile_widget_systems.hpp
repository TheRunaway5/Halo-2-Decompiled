#pragma once
// Pure native logic for saved-game profile widget reset (0x0023BE6B).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_saved_game_profile_widget {

inline constexpr std::uint32_t kResetBaseWidgetTarget = 0x23b844u;

struct SavedGameProfileWidgetReset {
    std::uint8_t base_fields[0x38];
    std::uint32_t profile_handle;
};
static_assert(offsetof(SavedGameProfileWidgetReset, profile_handle) == 0x38u);

namespace ui_script_startup_reset_saved_game_profile_widget {

enum class Access : unsigned {
    profile_handle_r,
    profile_handle_w,
};

enum class Outcome : unsigned {
    reset,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t addr = control.widget_ptr() + std::uint32_t(offsetof(SavedGameProfileWidgetReset, profile_handle));
    const std::uint32_t prev = memory.load32(Access::profile_handle_r, addr);
    memory.store32(Access::profile_handle_w, addr, control.and_zero(prev));
    control.tail_call_reset_base();
    return Outcome::reset;
}

} // namespace ui_script_startup_reset_saved_game_profile_widget
} // namespace halo2::native_ui_script_startup_reset_saved_game_profile_widget
