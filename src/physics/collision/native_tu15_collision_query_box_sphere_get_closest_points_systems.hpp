#pragma once
// Pure domain logic for TU1.5 Havok box-sphere getClosestPoints (2FC150).
// Transforms sphere center into box space via 2E46E0, handles exterior closest point
// (rsqrtss + Newton refinement + distance threshold) or interior minimum-penetration
// X/Y/Z axis selection, emits contact point via collector->addCdPoint (vtable+4),
// bracketed by optional RDTSC profiler markers.
#include <cstdint>

namespace halo2::native_collision_query_box_sphere_get_closest_points {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cea0u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41c394u;
inline constexpr std::uint32_t kAbsMask = 0x461950u;
inline constexpr std::uint32_t kSignMask = 0x461960u;
inline constexpr std::uint32_t kZeroFloat = 0x46a0e8u;
} // namespace globals

inline constexpr std::uint32_t kInverseTransformPointTarget = 0x2e46e0u;
inline constexpr std::uint32_t kFrameBytes = 0x64u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kThreeBits = 0x40400000u;
inline constexpr std::uint32_t kHalfBits = 0x3f000000u;
inline constexpr std::uint32_t kVtableAddPointOff = 0x4u;

namespace collision_query_box_sphere_get_closest_points {
enum class Outcome : unsigned {
    exterior_beyond_tolerance,
    exterior_within_tolerance,
    interior_x_axis,
    interior_y_axis,
    interior_z_axis,
};

template<class Port>
Outcome run(Port &port) {
    port.prologue_and_transform_sphere();
    Outcome out;
    if (port.is_exterior()) {
        if (port.compute_exterior_normal_and_check_tolerance()) {
            port.emit_contact_point();
            out = Outcome::exterior_within_tolerance;
        } else {
            port.discard_exterior_distance();
            out = Outcome::exterior_beyond_tolerance;
        }
    } else {
        const unsigned axis = port.compute_interior_normal();
        port.emit_contact_point();
        out = axis == 0u ? Outcome::interior_x_axis
            : (axis == 1u ? Outcome::interior_y_axis : Outcome::interior_z_axis);
    }
    port.profile_end_and_epilogue();
    return out;
}
} // namespace collision_query_box_sphere_get_closest_points

} // namespace halo2::native_collision_query_box_sphere_get_closest_points
