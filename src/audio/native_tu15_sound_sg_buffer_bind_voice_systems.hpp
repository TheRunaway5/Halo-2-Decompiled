#pragma once
// Native TU1.5 sound scatter-gather buffer voice bind (38BB72).
// Pure logic: maps 16-bit voice_id to entry index (voice_id * 4 + 2) with
// fixed count 4 and invokes 38BB54.
#include <cstdint>

namespace halo2::native_sound_sg_buffer_bind_voice {

inline constexpr std::uint32_t entries_per_voice = 4u;
inline constexpr std::uint32_t voice_entry_bias = 2u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

namespace sound_sg_buffer_bind_voice {

enum class Access : unsigned {
    arg_voice_id_read,
};

enum class Outcome : unsigned {
    bound_voice,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint16_t vid = memory.load16(arg_voice_id_read, frame.esp_off(4u));
    frame.call_bind_range(vid, entries_per_voice, voice_entry_bias);
    frame.finish(ret_pop_bytes);
    return Outcome::bound_voice;
}

} // namespace sound_sg_buffer_bind_voice
} // namespace halo2::native_sound_sg_buffer_bind_voice
