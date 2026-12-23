#pragma once
// Pure native logic for UI runtime subsystem initialization sequence (0x001410A7).
#include <cstdint>

namespace halo2::native_ui_script_startup_init_ui_runtime_subsystems {

inline constexpr std::uint32_t kInitUiGlobalsTarget = 0x1976cfu;
inline constexpr std::uint32_t kInitBitmapCacheTarget = 0x168ba3u;
inline constexpr std::uint32_t kInitUiInputStateTarget = 0x232a33u;

namespace ui_script_startup_init_ui_runtime_subsystems {

enum class Access : unsigned { unused };

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &, Control &control) {
    control.call_init_ui_globals();
    control.call_init_bitmap_cache();
    control.tail_call_init_ui_input();
    return Outcome::initialized;
}

} // namespace ui_script_startup_init_ui_runtime_subsystems
} // namespace halo2::native_ui_script_startup_init_ui_runtime_subsystems
