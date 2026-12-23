#pragma once
// Pure native logic for UI screen globals allocator & table zeroer (0x0013BC10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_ui_screen_globals {

inline constexpr std::uint32_t kScreenStateBytes = 0x1e4u;
inline constexpr std::uint32_t kScreenStatePtrAddr = 0x51df4cu;
inline constexpr std::uint32_t kScreenSlotTableAddr = 0x4f3220u;
inline constexpr std::uint32_t kScreenSlotTableDwords = 0x20u;
inline constexpr std::uint32_t kAllocRuntimePoolTarget = 0x126850u;
inline constexpr std::uint32_t kResetAllSlotsTarget = 0x13d710u;

struct UiScreenGlobalsTable {
    std::uint32_t entries[kScreenSlotTableDwords];
};
static_assert(offsetof(UiScreenGlobalsTable, entries) == 0x0u);

namespace ui_script_startup_init_ui_screen_globals {

enum class Access : unsigned {
    screen_state_ptr_w,
    slot_table_zero_w,
};

enum class Outcome : unsigned {
    initialized_forward,
    initialized_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter();
    const std::uint32_t screen_state = control.allocate_screen_state();
    const bool backward = control.direction_backward();
    control.push_clear_count();
    memory.store32(Access::screen_state_ptr_w, kScreenStatePtrAddr, screen_state);
    control.prepare_clear_loop();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = kScreenSlotTableAddr;
    for (std::uint32_t left = kScreenSlotTableDwords; left > 0u; --left) {
        memory.store32(Access::slot_table_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    control.tail_call_reset_all_slots();
    return backward ? Outcome::initialized_backward : Outcome::initialized_forward;
}

} // namespace ui_script_startup_init_ui_screen_globals
} // namespace halo2::native_ui_script_startup_init_ui_screen_globals
