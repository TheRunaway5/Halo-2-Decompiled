#pragma once
// Pure domain model for campaign camera controller tick (172CF0).
#include <cstdint>

namespace halo2::native_campaign_camera_tick_camera_controller {

namespace globals {
inline constexpr std::uint32_t kCameraDtFloat = 0x4f64a0u;
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kCameraSlotFlagsPtrBase = 0x4f64a8u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kTimersOffset = 0x9cu;
inline constexpr std::uint32_t kPoseAOffset = 0xcu;
inline constexpr std::uint32_t kPoseBOffset = 0x10cu;
inline constexpr std::uint32_t kDiffOutOffset = 0x320u;
inline constexpr std::uint8_t kBlockedFlagBit = 0x20u;
inline constexpr std::uint32_t kTimerCount = 6u;
} // namespace layout

inline constexpr std::uint32_t kDiffPoseStateTarget = 0x173a10u;
inline constexpr std::uint32_t kStepPrimaryTarget = 0x172d70u;
inline constexpr std::uint32_t kEvalCubicSplinesTarget = 0x173050u;
inline constexpr std::uint32_t kStepSecondaryTarget = 0x173250u;
inline constexpr std::uint32_t kStepTertiaryTarget = 0x173490u;

struct campaign_camera_tick_camera_controller {
    enum class Outcome : unsigned {
        controller_blocked = 0,
        ticked_all_positive = 1,
        ticked_with_clamped_timer = 2,
    };
};

} // namespace halo2::native_campaign_camera_tick_camera_controller
