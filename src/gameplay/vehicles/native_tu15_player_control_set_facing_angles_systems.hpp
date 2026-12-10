#pragma once
// Native TU1.5 player control facing angles setter (18A2A0).
// Pure logic: converts a 3D facing vector ([EAX]) into spherical yaw and pitch
// via x87 fpatan/fsqrt, stores them into player_control_globals[ECX], and wraps
// negative yaw by adding 2*pi (0x44923C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_player_control_set_facing_angles {

inline constexpr std::uint32_t player_control_globals_global = 0x4f9b54u;
inline constexpr std::uint32_t float_two_pi_global = 0x44923cu;
inline constexpr std::uint32_t player_control_stride = 0x94u;
inline constexpr std::uint32_t player_control_array_offset = 0x14u;

struct Vec3 {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3, x) == 0x0u);
static_assert(offsetof(Vec3, y) == 0x4u);
static_assert(offsetof(Vec3, z) == 0x8u);

struct PlayerControlEntry {
    std::uint8_t reserved0[0x10];
    std::uint32_t facing_yaw;
    std::uint32_t facing_pitch;
};
static_assert(offsetof(PlayerControlEntry, facing_yaw) == 0x10u);
static_assert(offsetof(PlayerControlEntry, facing_pitch) == 0x14u);

namespace player_control_set_facing_angles {

enum class Access : unsigned {
    dir_y_yaw_read,
    control_globals_read,
    dir_x_yaw_read,
    facing_yaw_write,
    dir_y_pitch_read,
    dir_x_pitch_read,
    dir_z_pitch_read,
    facing_pitch_write,
    facing_yaw_check_read,
    facing_yaw_wrap_read,
    two_pi_read,
    facing_yaw_wrap_write,
};

enum class Outcome : unsigned {
    yaw_nonnegative,
    yaw_wrapped,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t dir = frame.dir_ptr();
    const std::uint32_t y_yaw = memory.load32(dir_y_yaw_read, dir + offsetof(Vec3, y));
    frame.push_f32(y_yaw);
    const std::uint32_t globals = memory.load32(control_globals_read, player_control_globals_global);
    const std::uint32_t slot_off = frame.mul_player_stride();
    const std::uint32_t x_yaw = memory.load32(dir_x_yaw_read, dir + offsetof(Vec3, x));
    const std::uint32_t entry = frame.compute_yaw_and_entry(x_yaw, globals, slot_off);
    const std::uint32_t yaw_bits = frame.spill_yaw();
    memory.store32(facing_yaw_write, entry + offsetof(PlayerControlEntry, facing_yaw), yaw_bits);

    const std::uint32_t y_p = memory.load32(dir_y_pitch_read, dir + offsetof(Vec3, y));
    frame.push_f32(y_p);
    const std::uint32_t x_p = memory.load32(dir_x_pitch_read, dir + offsetof(Vec3, x));
    frame.push_f32(x_p);
    const std::uint32_t z_p = memory.load32(dir_z_pitch_read, dir + offsetof(Vec3, z));
    const std::uint32_t pitch_bits = frame.compute_and_spill_pitch(z_p);
    memory.store32(facing_pitch_write, entry + offsetof(PlayerControlEntry, facing_pitch), pitch_bits);

    const std::uint32_t yaw_chk = memory.load32(facing_yaw_check_read, entry + offsetof(PlayerControlEntry, facing_yaw));
    if (frame.is_yaw_negative(yaw_chk)) {
        const std::uint32_t yaw_raw = memory.load32(facing_yaw_wrap_read, entry + offsetof(PlayerControlEntry, facing_yaw));
        const std::uint32_t two_pi = memory.load32(two_pi_read, float_two_pi_global);
        const std::uint32_t wrapped = frame.add_two_pi(yaw_raw, two_pi);
        memory.store32(facing_yaw_wrap_write, entry + offsetof(PlayerControlEntry, facing_yaw), wrapped);
        frame.finish();
        return Outcome::yaw_wrapped;
    }

    frame.finish();
    return Outcome::yaw_nonnegative;
}

} // namespace player_control_set_facing_angles
} // namespace halo2::native_player_control_set_facing_angles
