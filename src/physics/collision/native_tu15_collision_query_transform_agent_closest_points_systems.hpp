#pragma once
// Pure domain logic for TU1.5 Havok transform-agent closest-points forwarder (2F6CA0).
// Computes the composed child transform via 2E44D0 into an aligned stack hkTransform,
// builds a local hkCdBody, and forwards to the child agent's virtual getClosestPoints (vtable+0x10).
#include <cstdint>

namespace halo2::native_collision_query_transform_agent_closest_points {

inline constexpr std::uint32_t kFrameBytes = 0x74u;
inline constexpr std::uint32_t kComposeTransformTarget = 0x2e44d0u;
inline constexpr std::uint32_t kVtableGetClosestPointsOff = 0x10u;

namespace collision_query_transform_agent_closest_points {
enum class Outcome : unsigned {
    forwarded,
};

template<class Port>
Outcome run(Port &port) {
    port.compose_transform_and_forward();
    return Outcome::forwarded;
}
} // namespace collision_query_transform_agent_closest_points

} // namespace halo2::native_collision_query_transform_agent_closest_points
