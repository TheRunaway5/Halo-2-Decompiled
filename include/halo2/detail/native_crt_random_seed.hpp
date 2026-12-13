#pragma once

#include <cstdint>

namespace halo2::native_crt_random_seed {

inline constexpr std::uint32_t multiplier = 0x343fdu;
inline constexpr std::uint32_t increment = 0x269ec3u;
inline constexpr unsigned output_shift = 16u;
inline constexpr std::uint32_t output_mask = 0x7fffu;

constexpr std::uint32_t advance(std::uint32_t seed) {
    return seed * multiplier + increment;
}

constexpr std::uint32_t draw(std::uint32_t seed) {
    return (seed >> output_shift) & output_mask;
}

} // namespace halo2::native_crt_random_seed
