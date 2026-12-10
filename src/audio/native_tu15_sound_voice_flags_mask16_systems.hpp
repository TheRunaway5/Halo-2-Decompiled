#pragma once
// Native TU1.5 sound voice 16-bit flag mask helper (38C5CA).
// Pure logic: atomically/in-place ANDs the 16-bit flags word at ECX with DX.
#include <cstdint>

namespace halo2::native_sound_voice_flags_mask16 {

inline constexpr std::uint32_t mask_width_bytes = 2u;

namespace sound_voice_flags_mask16 {

enum class Outcome : unsigned {
    masked,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.rmw_and16(mask_width_bytes);
    frame.finish();
    return Outcome::masked;
}

} // namespace sound_voice_flags_mask16
} // namespace halo2::native_sound_voice_flags_mask16
