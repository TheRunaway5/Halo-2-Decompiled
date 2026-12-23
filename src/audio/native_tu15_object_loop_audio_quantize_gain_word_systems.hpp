#pragma once
// Pure native domain logic for object loop audio quantize-gain-word (18B580).
#include <cstdint>

namespace halo2::native_object_loop_audio_quantize_gain_word {

namespace globals {
inline constexpr std::uint32_t kMaxGain = 0x46a2ecu;
inline constexpr std::uint32_t kQuantizeScale = 0x46a584u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x8u;

struct object_loop_audio_quantize_gain_word {
    enum class Outcome : unsigned {
        clamped_low,
        clamped_high,
        in_range,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        const auto outcome = b.clamp_gain();
        b.scale_and_spill();
        return outcome;
    }
};

} // namespace halo2::native_object_loop_audio_quantize_gain_word
