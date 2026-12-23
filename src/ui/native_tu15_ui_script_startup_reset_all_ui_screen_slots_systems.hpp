#pragma once
// Pure native logic for resetting all 4 UI screen slots (0x0013D710).
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_all_ui_screen_slots {

inline constexpr std::uint32_t kScreenSlotCount = 4u;
inline constexpr std::uint32_t kResetSlotTarget = 0x13d722u;

namespace ui_script_startup_reset_all_ui_screen_slots {

enum class Access : unsigned { unused };

enum class Outcome : unsigned {
    reset_all,
};

template<class Memory, class Control>
Outcome run(Memory &, Control &control) {
    control.begin_loop();
    do {
        control.call_reset_slot();
    } while (control.next_slot_and_continue());
    control.finish();
    return Outcome::reset_all;
}

} // namespace ui_script_startup_reset_all_ui_screen_slots
} // namespace halo2::native_ui_script_startup_reset_all_ui_screen_slots
