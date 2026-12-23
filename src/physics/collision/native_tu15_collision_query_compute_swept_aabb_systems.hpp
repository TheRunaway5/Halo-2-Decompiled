#pragma once
// Pure domain logic for TU1.5 Havok swept AABB computation (2F3190).
// Computes bodyA's transform relative to bodyB (0x2E4550), queries bodyA's shape AABB
// (vtable+0x18), transforms the linear cast displacement into bodyB space (0x2E47B0),
// and expands the output AABB min/max by min(0, disp) and max(0, disp).
#include <cstdint>

namespace halo2::native_collision_query_compute_swept_aabb {

namespace globals {
inline constexpr std::uint32_t kMulInverseTransformTarget = 0x2e4550u;
inline constexpr std::uint32_t kRotateInverseVectorTarget = 0x2e47b0u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x54u;
inline constexpr std::uint32_t kVtableGetAabbOff = 0x18u;

namespace collision_query_compute_swept_aabb {
enum class Outcome : unsigned {
    computed,
};

template<class Port>
Outcome run(Port &port) {
    port.compute_and_expand_aabb();
    return Outcome::computed;
}
} // namespace collision_query_compute_swept_aabb

} // namespace halo2::native_collision_query_compute_swept_aabb
