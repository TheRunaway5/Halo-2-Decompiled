#pragma once
// Pure domain logic for TU1.5 3D-to-2D polygon projection wrapper (242FA0).
// Clamps vertex count (EAX) to at most 48 (0x30), copies the (x, y) pairs of
// 12-byte vec3 vertices (EDI) into a 0x180-byte stack buffer (4x unrolled
// plus scalar tail), and calls 243040 to build the 2D convex hull.
#include <cstdint>

namespace halo2::native_light_portal_project_polygon_2d {

inline constexpr std::uint32_t kStackBufferBytes = 0x180u;
inline constexpr std::uint32_t kMaxVertices = 0x30u;
inline constexpr std::uint32_t kBuildHull2dTarget = 0x243040u;

namespace light_portal_project_polygon_2d {
enum class Outcome : unsigned {
    empty_or_nonpositive,
    scalar_only,
    unrolled_exact,
    unrolled_with_tail,
    clamped_to_max,
};

template<class Port>
Outcome project(Port &port) {
    const bool clamped = port.allocate_and_clamp_count();
    const bool ran_unrolled = port.copy_unrolled_blocks();
    const bool ran_tail = port.copy_scalar_tail();
    port.invoke_build_hull_and_epilogue();
    if (clamped) return Outcome::clamped_to_max;
    if (ran_unrolled) return ran_tail ? Outcome::unrolled_with_tail : Outcome::unrolled_exact;
    return ran_tail ? Outcome::scalar_only : Outcome::empty_or_nonpositive;
}
} // namespace light_portal_project_polygon_2d

} // namespace halo2::native_light_portal_project_polygon_2d
