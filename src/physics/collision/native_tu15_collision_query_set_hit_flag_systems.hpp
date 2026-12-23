#pragma once
// Pure domain logic for TU1.5 Havok collision query hit-flag setter (325D80).
// Marks a boolean hit flag byte at the caller-supplied pointer as true (1).
#include <cstdint>

namespace halo2::native_collision_query_set_hit_flag {

inline constexpr std::uint32_t kFlagArgOffset = 0x4u;
inline constexpr std::uint32_t kHitValue = 0x1u;

namespace collision_query_set_hit_flag {
enum class Outcome : unsigned {
    marked,
};

template<class Port>
Outcome run(Port &port) {
    port.mark_hit_flag();
    return Outcome::marked;
}
} // namespace collision_query_set_hit_flag

} // namespace halo2::native_collision_query_set_hit_flag
