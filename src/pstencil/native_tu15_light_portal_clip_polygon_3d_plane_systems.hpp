#pragma once
// Pure domain logic for TU1.5 3D polygon plane clipper (122640).
// Clips a 3D polygon (vec3[] vertices) against a 3D plane (nx, ny, nz, d)
// offset by +/-epsilon depending on the front_side boolean, using a 4x unrolled
// Sutherland-Hodgman edge loop plus scalar tail loop, capped at max_out.
// Returns the number of output vertices written.
#include <cstdint>

namespace halo2::native_light_portal_clip_polygon_3d_plane {

inline constexpr std::uint32_t kFrameBytes = 0x8u;

namespace light_portal_clip_polygon_3d_plane {
enum class Outcome : unsigned {
    empty_input,
    scalar_only,
    unrolled_exact,
    unrolled_with_tail,
    capacity_capped,
};

template<class Port>
Outcome clip(Port &port) {
    if (!port.prologue_and_check_nonempty()) {
        port.epilogue_empty();
        return Outcome::empty_input;
    }
    port.classify_closing_vertex();
    const int unrolled = port.clip_unrolled_blocks();
    if (unrolled < 0) {
        port.epilogue_normal();
        return Outcome::capacity_capped;
    }
    const int tail = port.clip_scalar_tail();
    port.epilogue_normal();
    if (tail < 0) return Outcome::capacity_capped;
    if (unrolled > 0) return tail > 0 ? Outcome::unrolled_with_tail : Outcome::unrolled_exact;
    return Outcome::scalar_only;
}
} // namespace light_portal_clip_polygon_3d_plane

} // namespace halo2::native_light_portal_clip_polygon_3d_plane
