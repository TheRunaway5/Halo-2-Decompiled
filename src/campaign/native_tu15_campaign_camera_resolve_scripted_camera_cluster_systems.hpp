#pragma once
// Pure domain model for campaign scripted camera BSP cluster resolution (16FD40).
#include <cstdint>

namespace halo2::native_campaign_camera_resolve_scripted_camera_cluster {

namespace globals {
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kCollisionBspPtr = 0x4ecc0cu;
inline constexpr std::uint32_t kStructureBspPtr = 0x4ecc18u;
inline constexpr std::uint32_t kModeJumpTable = 0x16fdf0u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraModeWordOffset = 0x2u;
inline constexpr std::uint32_t kPointModePosOffset = 0x18u;
inline constexpr std::uint32_t kSplineModePosOffset = 0x40u;
inline constexpr std::uint32_t kBspLeavesPtrOffset = 0x30u;
inline constexpr std::uint32_t kLeafStride = 0x8u;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;
inline constexpr std::uint32_t kModeJumpCasePoint = 0x16fd62u;
inline constexpr std::uint32_t kModeJumpCaseSpline = 0x16fd67u;
inline constexpr std::uint32_t kModeJumpCaseAnimated = 0x16fd9au;
inline constexpr std::uint32_t kModeJumpCaseObject = 0x16fdb3u;
} // namespace layout

inline constexpr std::uint32_t kBspFindLeafTarget = 0x14cdb0u;
inline constexpr std::uint32_t kEvaluateAnimatedPoseTarget = 0x16fe00u;
inline constexpr std::uint32_t kGetCinematicObjectTarget = 0x16f110u;
inline constexpr std::uint32_t kObjectGetCameraOriginTarget = 0x244f80u;
inline constexpr std::uint32_t kResolveLeafClusterTarget = 0x11e720u;

struct campaign_camera_resolve_scripted_camera_cluster {
    enum class Outcome : unsigned {
        unsupported_mode = 0,
        point_leaf_missing = 1,
        point_cluster_resolved = 2,
        animated_pose_failed = 3,
        animated_cluster_resolved = 4,
        object_camera_missing = 5,
        object_cluster_resolved = 6,
    };
};

} // namespace halo2::native_campaign_camera_resolve_scripted_camera_cluster
