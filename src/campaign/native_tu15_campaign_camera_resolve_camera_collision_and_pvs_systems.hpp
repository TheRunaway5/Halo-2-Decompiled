#pragma once
// Pure domain constants and outcome definitions for campaign camera collision & PVS resolution (173e30).
#include <cstdint>

namespace halo2::native_campaign_camera_resolve_camera_collision_and_pvs {

inline constexpr std::uint32_t kEntryAddress = 0x173e30u;
inline constexpr std::uint32_t kMaxSiteAddress = 0x17468bu;

inline constexpr std::uint32_t kCheckBasisOverrideTarget = 0xb1720u;
inline constexpr std::uint32_t kPrepareCameraPoseTarget = 0x174bf0u;
inline constexpr std::uint32_t kBisectCollisionTarget = 0x174690u;
inline constexpr std::uint32_t kResolveClusterLocationTarget = 0x11e600u;
inline constexpr std::uint32_t kActivateClusterPvsTarget = 0x3f4f0u;

namespace globals {
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kMaxRadius = 0x45695cu;
inline constexpr std::uint32_t kDefaultForwardPtr = 0x474d08u;
inline constexpr std::uint32_t kDefaultUpPtr = 0x474d10u;
inline constexpr std::uint32_t kMinFollowDist = 0x55d6e8u;
inline constexpr std::uint32_t kMaxFollowDist = 0x55d6ecu;
inline constexpr std::uint32_t kWorldCoordMin = 0x44ea9cu;
inline constexpr std::uint32_t kWorldCoordMax = 0x44eaa0u;
inline constexpr std::uint32_t kMaxBlendWeight = 0x55d6f0u;
inline constexpr std::uint32_t kNormalizeEpsilon = 0x46a0ecu;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kDefaultClipNear = 0x46a514u;
inline constexpr std::uint32_t kZeroThreshold = 0x46a0e8u;
inline constexpr std::uint32_t kBspGlobalsPtr = 0x4ecc18u;
inline constexpr std::uint32_t kPlayerSlotTablePtr = 0x4f54f0u;
inline constexpr std::uint32_t kPlayerDataArrayPtr = 0x4f54f4u;
inline constexpr std::uint32_t kCurrentBspIndex = 0x474c24u;
inline constexpr std::uint32_t kClusterCachePtr = 0x51df70u;
inline constexpr std::uint32_t kVerticalOffsetDouble = 0x46aa20u;
inline constexpr std::uint32_t kVerticalOffsetEpsilon = 0x46a12cu;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kPlayerRecordStride = 0x21cu;
inline constexpr std::uint32_t kBisectStepBits = 0x3ca3d70au;
inline constexpr std::uint32_t kInvalidCluster = 0xffffffffu;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;
} // namespace layout

namespace campaign_camera_resolve_camera_collision_and_pvs {
enum class Outcome : unsigned {
    direct_no_bisect,
    direct_bisected,
    transformed_no_pvs,
    transformed_with_pvs,
};
} // namespace campaign_camera_resolve_camera_collision_and_pvs

} // namespace halo2::native_campaign_camera_resolve_camera_collision_and_pvs
