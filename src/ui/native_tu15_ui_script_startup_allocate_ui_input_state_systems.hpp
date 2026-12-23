#pragma once
// Pure native logic for UI input state allocation (0x00232A33).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_ui_input_state {

inline constexpr std::uint32_t kInputStateSizeBytes = 0x14u;
inline constexpr std::uint32_t kInputStatePtrAddr = 0x50ed20u;
inline constexpr std::uint32_t kAllocPoolTarget = 0x126850u;

struct UiInputStateSlot {
    std::uint32_t state_ptr;
};
static_assert(offsetof(UiInputStateSlot, state_ptr) == 0x0u);

namespace ui_script_startup_allocate_ui_input_state {

enum class Access : unsigned {
    state_ptr_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ptr = control.allocate_state(kInputStateSizeBytes);
    memory.store32(Access::state_ptr_w, kInputStatePtrAddr, ptr);
    control.finish();
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_ui_input_state
} // namespace halo2::native_ui_script_startup_allocate_ui_input_state
