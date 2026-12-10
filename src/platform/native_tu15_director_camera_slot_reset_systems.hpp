#pragma once
// Native game logic for director camera slot reset, 158240.
// When the global director-override gate at 0x4F550C is zero, resets the
// indexed 0x140-byte director camera slot at 0x4F5520 + slot_index * 0x140:
// clears flags/timers/active flag, binds the default update callback 0x245400,
// and loads the default FOV float from 0x46A0D0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_director_camera_slot_reset {

inline constexpr std::uint32_t director_mode_gate_global = 0x4f550cu;
inline constexpr std::uint32_t default_fov_global = 0x46a0d0u;
inline constexpr std::uint32_t default_update_callback = 0x245400u;

inline constexpr std::uint32_t director_slot_array_base = 0x4f5520u;
inline constexpr std::uint32_t director_slot_stride = 0x140u;

struct DirectorCameraSlot {
    std::uint32_t update_callback;
    std::uint32_t timer_a;
    std::uint32_t timer_b;
    std::uint8_t pad_0c[0x40];
    std::uint16_t state_flags;
    std::uint8_t pad_4e[0xae];
    std::uint8_t active_flag;
    std::uint8_t pad_fd[0x03];
    std::uint32_t fov_radians_bits;
    std::uint8_t pad_104[0x3c];
};
static_assert(offsetof(DirectorCameraSlot, update_callback) == 0x00u);
static_assert(offsetof(DirectorCameraSlot, timer_a) == 0x04u);
static_assert(offsetof(DirectorCameraSlot, timer_b) == 0x08u);
static_assert(offsetof(DirectorCameraSlot, state_flags) == 0x4cu);
static_assert(offsetof(DirectorCameraSlot, active_flag) == 0xfcu);
static_assert(offsetof(DirectorCameraSlot, fov_radians_bits) == 0x100u);
static_assert(sizeof(DirectorCameraSlot) == director_slot_stride);

namespace director_camera_slot_reset {

enum class Access : unsigned {
    director_mode_gate_read,
    slot_state_flags_write,
    slot_timer_a_write,
    slot_timer_b_write,
    default_fov_read,
    slot_update_callback_write,
    slot_fov_write,
    slot_active_flag_write,
};

enum class Outcome : unsigned {
    gate_nonzero,
    reset_slot,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t gate = memory.load32(Access::director_mode_gate_read, director_mode_gate_global);
    if (!frame.clear_zero_and_check_gate(gate)) {
        frame.finish();
        return Outcome::gate_nonzero;
    }

    const std::uint32_t offset = frame.zero_xmm0_and_scale_slot_offset();
    const std::uint32_t slot_base = director_slot_array_base + offset;
    memory.store16(Access::slot_state_flags_write,
        slot_base + offsetof(DirectorCameraSlot, state_flags), 0u);
    const std::uint32_t zero_f32_bits = frame.xmm0_scalar_bits();
    memory.store32(Access::slot_timer_a_write,
        slot_base + offsetof(DirectorCameraSlot, timer_a), zero_f32_bits);
    memory.store32(Access::slot_timer_b_write,
        slot_base + offsetof(DirectorCameraSlot, timer_b), zero_f32_bits);
    (void)memory.load32(Access::default_fov_read, default_fov_global);
    memory.store32(Access::slot_update_callback_write,
        slot_base + offsetof(DirectorCameraSlot, update_callback), default_update_callback);
    memory.store32(Access::slot_fov_write,
        slot_base + offsetof(DirectorCameraSlot, fov_radians_bits), frame.xmm0_scalar_bits());
    memory.store8(Access::slot_active_flag_write,
        slot_base + offsetof(DirectorCameraSlot, active_flag), 0u);
    frame.finish();
    return Outcome::reset_slot;
}

} // namespace director_camera_slot_reset
} // namespace halo2::native_director_camera_slot_reset
