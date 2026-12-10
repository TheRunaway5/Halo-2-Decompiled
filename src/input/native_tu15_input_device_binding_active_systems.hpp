#pragma once
// Native TU1.5 input device binding activity predicate (149E96).
// Pure logic: returns 1 if either the primary or secondary device handle slot
// on the binding record is nonzero, else 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_input_device_binding_active {

struct InputDeviceBinding {
    std::uint32_t reserved[2];
    std::uint32_t primary_handle;
    std::uint32_t secondary_handle;
};
static_assert(offsetof(InputDeviceBinding, primary_handle) == 0x8u);
static_assert(offsetof(InputDeviceBinding, secondary_handle) == 0xcu);

namespace input_device_binding_active {

enum class Access : unsigned {
    primary_handle_read,
    secondary_handle_read,
};

enum class Outcome : unsigned {
    inactive,
    primary_active,
    secondary_active,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t binding = frame.eax_val();
    const std::uint32_t primary = memory.load32(primary_handle_read, binding + offsetof(InputDeviceBinding, primary_handle));
    if (frame.is_nonzero(primary, 0x149e9au)) {
        frame.finish_active();
        return Outcome::primary_active;
    }
    const std::uint32_t secondary = memory.load32(secondary_handle_read, binding + offsetof(InputDeviceBinding, secondary_handle));
    if (frame.is_nonzero(secondary, 0x149ea0u)) {
        frame.finish_active();
        return Outcome::secondary_active;
    }
    frame.finish_inactive();
    return Outcome::inactive;
}

} // namespace input_device_binding_active
} // namespace halo2::native_input_device_binding_active
