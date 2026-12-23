#pragma once
// Pure domain logic for TU1.5 portal frustum volume intersection (1677B0).
// Builds a frustum wireframe (either 12 edges via ray-plane intersection of
// 4 frustum rays when volA has a portal plane, or 8 edges directly from 5
// stored vertices), clips it against volB via 1681C0, intersects the two 2D
// screen-space AABBs, optionally projects the clipped 3D vertices to a 2D hull
// via 242FA0, stores the resulting depth interval, and returns hit status.
#include <cstdint>

namespace halo2::native_light_portal_intersect_volumes {

namespace globals {
inline constexpr std::uint32_t kLightWorldState = 0x4ecc18u;
inline constexpr std::uint32_t kOneFloat = 0x46a0dcu;
inline constexpr std::uint32_t kMinDepthFloat = 0x46a5a0u;
inline constexpr std::uint32_t kDefaultBoundsPtr = 0x474d40u;
inline constexpr std::uint32_t kClipFrustumVolumeTarget = 0x1681c0u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x374u;
inline constexpr std::uint32_t kProjectPoly2dTarget = 0x242fa0u;

namespace light_portal_intersect_volumes {
enum class Outcome : unsigned {
    plane_frustum_rejected,
    plane_frustum_hit_no_hull,
    plane_frustum_hit_with_hull,
    direct_frustum_rejected,
    direct_frustum_hit_with_hull,
};

template<class Port>
Outcome intersect(Port &port) {
    const bool has_plane = port.prologue_and_init_edge_tables();
    if (has_plane) {
        port.build_plane_intersected_frustum();
    } else {
        port.copy_direct_frustum_vertices();
    }
    port.pack_edges_and_clip_volume();
    const int res = port.finalize_bounds_and_optional_hull();
    if (has_plane) {
        if (res == 0) return Outcome::plane_frustum_rejected;
        return (res == 2) ? Outcome::plane_frustum_hit_with_hull : Outcome::plane_frustum_hit_no_hull;
    }
    return (res == 0) ? Outcome::direct_frustum_rejected : Outcome::direct_frustum_hit_with_hull;
}
} // namespace light_portal_intersect_volumes

} // namespace halo2::native_light_portal_intersect_volumes
