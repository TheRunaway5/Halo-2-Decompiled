#pragma once
// Native game logic for TU1.5 unit airborne falling scream trigger (E6B30).
// Computes a unit's airborne duration (signed byte airborne ticks * tick length)
// and, if above the minimum threshold, queries linear velocity (BC200) and fires
// a vocalization event (E72E0) when squared speed exceeds the threshold.
#include <cstdint>

namespace halo2::native_unit_airborne_scream {

namespace globals {
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t game_time = 0x51df54u;
inline constexpr std::uint32_t min_airborne_seconds = 0x46a178u;
inline constexpr std::uint32_t min_speed_squared = 0x46a0d0u;
} // namespace globals

inline constexpr std::uint32_t event_scale_one = 0x3f800000u;
inline constexpr std::uint32_t event_kind = 2u;
inline constexpr std::uint32_t event_channel = 2u;

enum class Access : unsigned {
    object_headers_ptr,
    object_data_ptr,
    unit_ptr,
    airborne_ticks,
    game_time_ptr,
    tick_length,
    min_airborne_time,
    vel_z,
    vel_y,
    vel_x,
    min_speed_sq,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    const std::uint32_t headers = memory.load32(object_headers_ptr, globals::object_headers);
    const std::uint32_t data = memory.load32(object_data_ptr, headers + 0x44u);
    const std::uint32_t unit_slot = frame.unit_slot_index();
    const std::uint32_t unit = memory.load32(unit_ptr, data + unit_slot * 4u + 0x08u);

    const std::uint32_t ticks_raw = memory.load8(airborne_ticks, unit + 0x39au);
    const std::uint32_t game_time = memory.load32(game_time_ptr, globals::game_time);
    frame.convert_ticks_to_float(ticks_raw);
    frame.scale_airborne_time(memory.load32(tick_length, game_time + 0x04u));

    frame.open_velocity_frame();
    const std::uint32_t min_time = memory.load32(min_airborne_time, globals::min_airborne_seconds);
    if (frame.airborne_exceeds(min_time)) {
        frame.query_velocity();
        const std::uint32_t vz = memory.load32(vel_z, frame.local(0x08u));
        frame.square_z(vz);
        const std::uint32_t vy = memory.load32(vel_y, frame.local(0x04u));
        frame.square_y(vy);
        const std::uint32_t vx = memory.load32(vel_x, frame.local(0x00u));
        frame.accumulate_xy_and_square_x(vx);

        const std::uint32_t min_sq = memory.load32(min_speed_sq, globals::min_speed_squared);
        if (frame.speed_sq_exceeds(min_sq))
            frame.trigger_scream_event();
    }

    frame.finish();
}

} // namespace halo2::native_unit_airborne_scream
