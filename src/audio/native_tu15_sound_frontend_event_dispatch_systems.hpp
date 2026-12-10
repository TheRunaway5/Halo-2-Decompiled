#pragma once
// Native TU1.5 sound frontend voice-completion event filter (389132).
// Pure logic: if event_code == 0x8000, forwards voice_id to 388B72.
#include <cstdint>

namespace halo2::native_sound_frontend_event_dispatch {

inline constexpr std::uint32_t voice_complete_event_code = 0x8000u;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

namespace sound_frontend_event_dispatch {

enum class Access : unsigned {
    arg_event_code_read,
    arg_voice_id_read,
};

enum class Outcome : unsigned {
    event_ignored,
    voice_event_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t code = memory.load32(arg_event_code_read, frame.esp_off(4u));
    if (!frame.is_voice_complete_event(code, voice_complete_event_code)) {
        frame.finish(ret_pop_bytes);
        return Outcome::event_ignored;
    }
    const std::uint32_t vid = memory.load32(arg_voice_id_read, frame.esp_off(8u));
    frame.call_voice_complete(vid);
    frame.finish(ret_pop_bytes);
    return Outcome::voice_event_dispatched;
}

} // namespace sound_frontend_event_dispatch
} // namespace halo2::native_sound_frontend_event_dispatch
