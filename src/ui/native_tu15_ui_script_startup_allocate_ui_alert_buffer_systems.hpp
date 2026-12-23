#pragma once
// Pure native logic for UI alert buffer allocation (0x001AB975).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_ui_alert_buffer {

inline constexpr std::uint32_t kAlertBufferSizeBytes = 0xbc8u;
inline constexpr std::uint32_t kAlertBufferPtrAddr = 0x52be3cu;
inline constexpr std::uint32_t kAllocPoolTarget = 0x126850u;

struct AlertBufferSlot {
    std::uint32_t buffer_ptr;
};
static_assert(offsetof(AlertBufferSlot, buffer_ptr) == 0x0u);

namespace ui_script_startup_allocate_ui_alert_buffer {

enum class Access : unsigned {
    buffer_ptr_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ptr = control.allocate_alert_buffer(kAlertBufferSizeBytes);
    memory.store32(Access::buffer_ptr_w, kAlertBufferPtrAddr, ptr);
    control.finish();
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_ui_alert_buffer
} // namespace halo2::native_ui_script_startup_allocate_ui_alert_buffer
