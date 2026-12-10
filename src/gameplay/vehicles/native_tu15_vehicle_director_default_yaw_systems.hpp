#pragma once
// Native TU1.5 vehicle director default yaw initializer (382360).
// Loads the default yaw float constant (0x46A164) and writes it into the
// vehicle director yaw global (0x56D324).
#include <cstdint>

namespace halo2::native_vehicle_director_default_yaw {

inline constexpr std::uint32_t default_yaw_const_global = 0x46a164u;
inline constexpr std::uint32_t director_yaw_global = 0x56d324u;

struct vehicle_director_default_yaw {
    enum class Access : unsigned {
        default_yaw_read,
        director_yaw_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t bits = memory.load32(default_yaw_read, default_yaw_const_global);
        memory.store32(director_yaw_write, director_yaw_global, bits);
        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_vehicle_director_default_yaw
