#pragma once
// Native TU1.5 DirectSound APU scratch buffer byte-size query (38F53E).
// Returns constant 0xF458 (62,552 bytes) in EAX.
#include <cstdint>

namespace halo2::native_sound_apu_scratch_size {

inline constexpr std::uint32_t apu_scratch_bytes = 0xf458u;

struct sound_apu_scratch_size {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        returned_size,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        frame.finish(apu_scratch_bytes);
        return Outcome::returned_size;
    }
};

} // namespace halo2::native_sound_apu_scratch_size
