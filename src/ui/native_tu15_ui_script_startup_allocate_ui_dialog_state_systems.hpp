#pragma once
// Pure native logic for UI dialog state buffer allocation (0x0025A71C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_ui_dialog_state {

inline constexpr std::uint32_t kDialogStateSizeBytes = 0x13a8u;
inline constexpr std::uint32_t kDialogStatePtrAddr = 0x50eeccu;
inline constexpr std::uint32_t kAllocPoolTarget = 0x126850u;

struct UiDialogStateSlot {
    std::uint32_t state_ptr;
};
static_assert(offsetof(UiDialogStateSlot, state_ptr) == 0x0u);

namespace ui_script_startup_allocate_ui_dialog_state {

enum class Access : unsigned {
    state_ptr_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ptr = control.allocate_state(kDialogStateSizeBytes);
    memory.store32(Access::state_ptr_w, kDialogStatePtrAddr, ptr);
    control.finish();
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_ui_dialog_state
} // namespace halo2::native_ui_script_startup_allocate_ui_dialog_state
