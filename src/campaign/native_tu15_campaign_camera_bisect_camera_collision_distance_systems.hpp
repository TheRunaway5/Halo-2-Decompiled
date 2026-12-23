#pragma once
// Pure domain model for campaign camera collision distance bisection (174690).
#include <cstdint>

namespace halo2::native_campaign_camera_bisect_camera_collision_distance {

namespace globals {
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kStructureBspPtr = 0x4ecc18u;
inline constexpr std::uint32_t kProbeHalfWidthScale = 0x45f854u;
inline constexpr std::uint32_t kFloatHalf = 0x46a0ccu;
inline constexpr std::uint32_t kBisectTolerance = 0x46a178u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kClusterStride = 0xb0u;
inline constexpr std::uint32_t kDefaultCollisionFlags = 0x808c0fu;
inline constexpr std::uint32_t kFilteredCollisionFlags = 0x808c0du;
inline constexpr std::uint32_t kBisectIterations = 0xau;
inline constexpr std::uint16_t kProbeCount = 4u;
} // namespace layout

inline constexpr std::uint32_t kLocatePointBspTarget = 0x11e600u;
inline constexpr std::uint32_t kRaycastSegmentTarget = 0x174b60u;
inline constexpr std::uint32_t kCollisionTestVectorTarget = 0x16c620u;

struct campaign_camera_bisect_camera_collision_distance {
    enum class Outcome : unsigned {
        no_side_hit_center_only = 0,
        bisected_positive_blend = 1,
        bisected_negative_blend = 2,
    };
};

} // namespace halo2::native_campaign_camera_bisect_camera_collision_distance
