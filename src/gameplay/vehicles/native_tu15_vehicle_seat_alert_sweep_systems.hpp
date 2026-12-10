#pragma once
// Pure game logic for vehicle seat alert sweep, 19B180.
// When global enable [0x51DFA0] != 0 and suppress [0x51DFB1] == 0, iterates
// the 16 alert slots from 0x51ED74 to 0x51EEF4 (stride 0x18), querying
// 0x1648E0(slot_index) and latching any zero alert byte to 1.
#include <cstdint>

namespace halo2::native_vehicle_seat_alert_sweep {

inline constexpr std::uint32_t alert_enabled_global = 0x51dfa0u;
inline constexpr std::uint32_t alert_suppressed_global = 0x51dfb1u;
inline constexpr std::uint32_t alert_slots_begin = 0x51ed74u;
inline constexpr std::uint32_t alert_slots_end = 0x51eef4u;
inline constexpr std::uint32_t alert_slot_stride = 0x18u;
inline constexpr std::uint32_t seat_alert_query_target = 0x1648e0u;

namespace vehicle_seat_alert_sweep {

enum class Access : unsigned {
    enabled_flag_read,
    suppressed_flag_read,
    slot_flag_read,
    slot_flag_write,
};

enum class Outcome : unsigned {
    disabled_early,
    suppressed_early,
    query_false,
    already_latched,
    latched_alert,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint8_t enabled = memory.load8(enabled_flag_read, alert_enabled_global);
    if (!frame.is_nonzero_byte(enabled)) {
        frame.note(Outcome::disabled_early);
        frame.finish(false);
        return;
    }

    const std::uint8_t suppressed = memory.load8(suppressed_flag_read, alert_suppressed_global);
    if (frame.is_nonzero_byte(suppressed)) {
        frame.note(Outcome::suppressed_early);
        frame.finish(false);
        return;
    }

    frame.begin_loop(alert_slots_begin);
    for (;;) {
        const std::uint8_t hit = frame.call_seat_query(seat_alert_query_target);
        if (!frame.is_nonzero_byte(hit)) {
            frame.note(Outcome::query_false);
        } else {
            const std::uint32_t slot_ptr = frame.slot_ptr();
            const std::uint8_t cur = memory.load8(slot_flag_read, slot_ptr);
            if (frame.is_zero_byte_cmp(cur)) {
                memory.store8(slot_flag_write, slot_ptr, 1u);
                frame.note(Outcome::latched_alert);
            } else {
                frame.note(Outcome::already_latched);
            }
        }
        if (!frame.advance_and_continue(alert_slot_stride, alert_slots_end)) break;
    }

    frame.finish(true);
}

} // namespace vehicle_seat_alert_sweep
} // namespace halo2::native_vehicle_seat_alert_sweep
