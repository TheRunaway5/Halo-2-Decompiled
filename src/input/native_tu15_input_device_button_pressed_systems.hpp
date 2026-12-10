#pragma once
// Native TU1.5 input device button state test (23BC5B).
// Pure logic: checks whether bit `button_bit` is set in the 16-bit sign-extended
// button mask pointed to by `device->state_ptr`.
#include <cstddef>
#include <cstdint>

namespace halo2::native_input_device_button_pressed {

inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct InputDevice {
    std::uint8_t reserved[0x34];
    std::uint32_t state_ptr;
};
static_assert(offsetof(InputDevice, state_ptr) == 0x34u);

struct InputDeviceState {
    std::uint32_t reserved[2];
    std::int16_t button_mask;
};
static_assert(offsetof(InputDeviceState, button_mask) == 0x8u);

namespace input_device_button_pressed {

enum class Access : unsigned {
    state_ptr_read,
    button_mask_read,
    arg_bit_read,
};

enum class Outcome : unsigned {
    null_state,
    button_clear,
    button_pressed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t state = memory.load32(state_ptr_read, frame.ecx_val() + offsetof(InputDevice, state_ptr));
    if (frame.clear_al_and_is_null(state)) {
        frame.finish(ret_pop_bytes);
        return Outcome::null_state;
    }
    (void)memory.load16(button_mask_read, state + offsetof(InputDeviceState, button_mask));
    const std::uint32_t bit = memory.load32(arg_bit_read, frame.esp_off(4u));
    const bool pressed = frame.test_button_bit(bit);
    frame.finish(ret_pop_bytes);
    return pressed ? Outcome::button_pressed : Outcome::button_clear;
}

} // namespace input_device_button_pressed
} // namespace halo2::native_input_device_button_pressed
