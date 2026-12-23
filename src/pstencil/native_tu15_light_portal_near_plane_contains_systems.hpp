#pragma once
// Pure domain logic for TU1.5 near-plane portal 2D polygon containment (1767A0).
// Finds the dominant axis of the portal plane via 123210, projects the view
// origin onto the plane, maps the projected point and all 3D portal polygon
// vertices onto the 2D axis pair from table 0x44AC8C (4x unrolled + scalar tail),
// and tests 2D containment via 243510 with epsilon 1e-4f.
#include <cstdint>

namespace halo2::native_light_portal_near_plane_contains {

namespace globals {
inline constexpr std::uint32_t kProjectionAxisTable = 0x44ac8cu;
inline constexpr std::uint32_t kDominantAxisTarget = 0x123210u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x420u;
inline constexpr std::uint32_t kEpsilonBits = 0x38d1b717u;
inline constexpr std::uint32_t kPointInPolygon2dTarget = 0x243510u;

namespace light_portal_near_plane_contains {
enum class Outcome : unsigned {
    empty_vertices,
    scalar_only_outside,
    scalar_only_inside,
    unrolled_exact_inside,
    unrolled_with_tail_outside,
};

template<class Port>
Outcome test(Port &port) {
    port.project_view_origin_onto_plane();
    const bool ran_unrolled = port.project_vertices_unrolled();
    const bool ran_tail = port.project_vertices_tail();
    const bool inside = port.test_2d_containment_and_epilogue();
    if (ran_unrolled) {
        return ran_tail ? Outcome::unrolled_with_tail_outside : Outcome::unrolled_exact_inside;
    }
    if (!ran_tail) return Outcome::empty_vertices;
    return inside ? Outcome::scalar_only_inside : Outcome::scalar_only_outside;
}
} // namespace light_portal_near_plane_contains

} // namespace halo2::native_light_portal_near_plane_contains
