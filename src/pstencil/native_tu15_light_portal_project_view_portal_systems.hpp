#pragma once
// Pure domain logic for TU1.5 view-space portal projection & classification (1763B0).
// Looks up a world portal in the view-portal cache bitmask; on a miss, reserves
// 64 vertex slots in the view vertex arena, transforms portal 3D vertices via
// 1454D0, clips against the near plane via 122640, classifies plane side via
// 176720, perspective-projects clipped vertices to 2D NDC and updates bounds/
// min-depth, handles near-plane straddling portals (full screen copy or padded
// quad), applies optional far-clip culling, trims the arena, and marks the cache.
#include <cstdint>

namespace halo2::native_light_portal_project_view_portal {

namespace globals {
inline constexpr std::uint32_t kLargeFloat = 0x45695cu;
inline constexpr std::uint32_t kEmptyBoundsPtr = 0x474d3cu;
inline constexpr std::uint32_t kOneFloat = 0x46a0dcu;
inline constexpr std::uint32_t kNearClipDouble = 0x46a598u;
inline constexpr std::uint32_t kPadEpsilonFloat = 0x46a4d4u;
inline constexpr std::uint32_t kTransformPointsTarget = 0x1454d0u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x610u;
inline constexpr std::uint32_t kMaxArenaVertices = 0x1400u;
inline constexpr std::uint32_t kReserveVertices = 0x40u;
inline constexpr std::uint32_t kClip3dPlaneTarget = 0x122640u;
inline constexpr std::uint32_t kClassifyPlaneSideTarget = 0x176720u;

namespace light_portal_project_view_portal {
enum class Outcome : unsigned {
    cache_hit,
    arena_full,
    classified_invisible,
    projected_normal,
    projected_near_hit_screen_copy,
    projected_near_miss_padded_quad,
};

template<class Port>
Outcome project(Port &port) {
    if (port.prologue_and_check_cache_hit()) {
        port.epilogue_hit();
        return Outcome::cache_hit;
    }
    if (!port.check_arena_capacity()) {
        port.epilogue_null();
        return Outcome::arena_full;
    }
    const std::uint8_t side = port.transform_clip_and_classify();
    if (side == 0u) {
        port.mark_cached_after_invisible();
        port.epilogue_hit();
        return Outcome::classified_invisible;
    }
    port.perspective_project_vertices(side);
    const int straddle = port.handle_straddling_and_far_clip();
    port.trim_arena_and_mark_cached();
    port.epilogue_hit();
    if (straddle == 1) return Outcome::projected_near_hit_screen_copy;
    if (straddle == 2) return Outcome::projected_near_miss_padded_quad;
    return Outcome::projected_normal;
}
} // namespace light_portal_project_view_portal

} // namespace halo2::native_light_portal_project_view_portal
