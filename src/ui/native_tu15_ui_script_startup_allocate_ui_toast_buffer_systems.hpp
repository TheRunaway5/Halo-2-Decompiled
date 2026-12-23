#pragma once
// Pure native logic for UI toast buffer allocation (0x0025B5CA).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_ui_toast_buffer {

inline constexpr std::uint32_t kToastBufferSizeBytes = 0xc0u;
inline constexpr std::uint32_t kToastBufferPtrAddr = 0x50eed0u;
inline constexpr std::uint32_t kAllocPoolTarget = 0x126850u;

struct UiToastBufferSlot {
    std::uint32_t buffer_ptr;
};
static_assert(offsetof(UiToastBufferSlot, buffer_ptr) == 0x0u);

namespace ui_script_startup_allocate_ui_toast_buffer {

enum class Access : unsigned {
    buffer_ptr_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ptr = control.allocate_buffer(kToastBufferSizeBytes);
    memory.store32(Access::buffer_ptr_w, kToastBufferPtrAddr, ptr);
    control.finish();
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_ui_toast_buffer
} // namespace halo2::native_ui_script_startup_allocate_ui_toast_buffer
