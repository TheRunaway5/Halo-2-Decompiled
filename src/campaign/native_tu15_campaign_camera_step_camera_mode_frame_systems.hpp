#pragma once
// Pure domain constants and outcome definitions for campaign camera mode frame step (1723d0).
#include <cstdint>

namespace halo2::native_campaign_camera_step_camera_mode_frame {

inline constexpr std::uint32_t kEntryAddress = 0x1723d0u;
inline constexpr std::uint32_t kMaxSiteAddress = 0x172cedu;

inline constexpr std::uint32_t kTickActiveModeTarget = 0x175380u;
inline constexpr std::uint32_t kInvertRelativeTransformTarget = 0x144090u;
inline constexpr std::uint32_t kMultiplyRelativeTransformTarget = 0x145560u;

namespace globals {
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kWeightClampMax = 0x46a11cu;
inline constexpr std::uint32_t kIdentityTransformPtr = 0x474d30u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kWeightSlotCount = 6u;
inline constexpr std::uint32_t kTransformDwordCount = 13u;
inline constexpr std::uint32_t kModeCopyDwordCount = 0x2bu;
} // namespace layout

namespace campaign_camera_step_camera_mode_frame {
enum class Outcome : unsigned {
    inactive_mode,
    world_space_copy_only,
    same_relative_frame,
    rebased_camera_vectors,
};
} // namespace campaign_camera_step_camera_mode_frame

} // namespace halo2::native_campaign_camera_step_camera_mode_frame
