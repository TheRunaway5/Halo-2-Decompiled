#pragma once
// Native TU1.5 vehicle director default pitch initializer (382380).
// Loads the default pitch float constant (0x46A5F8) and writes it into the
// vehicle director pitch global (0x56D328).
#include <cstdint>

namespace halo2::native_vehicle_director_default_pitch {

inline constexpr std::uint32_t default_pitch_const_global = 0x46a5f8u;
inline constexpr std::uint32_t director_pitch_global = 0x56d328u;

struct vehicle_director_default_pitch {
    enum class Access : unsigned {
        default_pitch_read,
        director_pitch_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t bits = memory.load32(default_pitch_read, default_pitch_const_global);
        memory.store32(director_pitch_write, director_pitch_global, bits);
        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_vehicle_director_default_pitch
