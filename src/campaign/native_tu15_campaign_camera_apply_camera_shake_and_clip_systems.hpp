#pragma once
// Pure domain model for campaign camera shake composition and collision clip (171A50).
#include <cstdint>

namespace halo2::native_campaign_camera_apply_camera_shake_and_clip {

namespace globals {
inline constexpr std::uint32_t kIdentityTransformPtr = 0x474d30u;
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kFirstPersonCameraGlobalsPtr = 0x4f6498u;
inline constexpr std::uint32_t kGameTimeGlobalsPtr = 0x51df54u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kClipPullbackScale = 0x46a194u;
inline constexpr std::uint32_t kDefaultForwardPtr = 0x474d08u;
inline constexpr std::uint32_t kDefaultUpPtr = 0x474d10u;
inline constexpr std::uint32_t kStructureBspPtr = 0x4ecc18u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kFpSlotStride = 0x20ccu;
inline constexpr std::uint32_t kTransformDwordCount = 0xdu;
inline constexpr std::uint32_t kClusterStride = 0xb0u;
} // namespace layout

inline constexpr std::uint32_t kGetDirectorModeTarget = 0x158290u;
inline constexpr std::uint32_t kMultiplyMatrixTarget = 0x145560u;
inline constexpr std::uint32_t kAccumulateCameraShakeTarget = 0x157220u;
inline constexpr std::uint32_t kValidateBasisTarget = 0xb1720u;
inline constexpr std::uint32_t kNormalizeVectorTarget = 0x122b60u;
inline constexpr std::uint32_t kLocatePointBspTarget = 0x11e600u;
inline constexpr std::uint32_t kRaycastSegmentTarget = 0x174b60u;

struct campaign_camera_apply_camera_shake_and_clip {
    enum class Outcome : unsigned {
        invalid_player_unchanged = 0,
        shaken_and_unclipped = 1,
        shaken_and_clipped = 2,
        repaired_basis_clipped = 3,
    };
};

} // namespace halo2::native_campaign_camera_apply_camera_shake_and_clip
