#pragma once
// Native TU1.5 sound frontend hardware notification poll (3891B3).
// Pure logic: polls MMIO status 0xFE801100 and notification pair 0xFE801300/
// 0xFE801304; if status mask 0xF00 is all-ones, dispatches event via 389132,
// then acknowledges channels 0 and 1 on ctx+8 via 38E5AB.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_poll_notify {

inline constexpr std::uint32_t mmio_status_addr = 0xfe801100u;
inline constexpr std::uint32_t mmio_event_code_addr = 0xfe801300u;
inline constexpr std::uint32_t mmio_event_param_addr = 0xfe801304u;
inline constexpr std::uint32_t notify_ready_mask = 0xf00u;
inline constexpr std::uint32_t event_code_mask = 0xffffu;
inline constexpr std::uint32_t ack_channel_offset = 0x8u;

namespace sound_frontend_poll_notify {

enum class Access : unsigned {
    mmio_status_read,
    mmio_event_code_read,
    mmio_event_param_read,
};

enum class Outcome : unsigned {
    no_notify_event,
    notify_event_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t status = memory.load32(mmio_status_read, mmio_status_addr);
    const bool ready = frame.prologue_and_check_status(status, notify_ready_mask);
    const std::uint32_t ev_code = memory.load32(mmio_event_code_read, mmio_event_code_addr);
    const std::uint32_t ev_param = memory.load32(mmio_event_param_read, mmio_event_param_addr);
    if (ready) {
        frame.call_event_dispatch(ev_code, ev_param, event_code_mask);
    }
    frame.call_ack_channels(ack_channel_offset);
    frame.finish();
    return ready ? Outcome::notify_event_dispatched : Outcome::no_notify_event;
}

} // namespace sound_frontend_poll_notify
} // namespace halo2::native_sound_frontend_poll_notify
