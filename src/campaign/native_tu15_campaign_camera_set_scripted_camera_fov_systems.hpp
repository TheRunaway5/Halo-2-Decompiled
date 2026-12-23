#pragma once
// Pure domain model for campaign scripted camera FOV transition setup (16F5A0).
#include <cstdint>

namespace halo2::native_campaign_camera_set_scripted_camera_fov {

namespace globals {
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kCinematicGlobalsPtr = 0x51df50u;
inline constexpr std::uint32_t kDefaultFovRadians = 0x55d6e4u;
inline constexpr std::uint32_t kMinFovRadians = 0x55d6e8u;
inline constexpr std::uint32_t kMaxFovRadians = 0x55d6ecu;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kSecondsPerTick = 0x46a17cu;
inline constexpr std::uint32_t kDegreesToRadians = 0x46a164u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCinematicActiveByteOffset = 0x5u;
inline constexpr std::uint32_t kFovElapsedOffset = 0x4u;
inline constexpr std::uint32_t kFovDurationOffset = 0x8u;
inline constexpr std::uint32_t kFovStartOffset = 0xcu;
inline constexpr std::uint32_t kFovTargetOffset = 0x10u;
inline constexpr std::uint32_t kFloatExponentMask = 0x7f800000u;
} // namespace layout

struct campaign_camera_set_scripted_camera_fov {
    enum class Outcome : unsigned {
        fov_kept_default_start = 0,
        fov_kept_interpolated = 1,
        fov_kept_clamped_end = 2,
        fov_cleared_invalid_target = 3,
    };
};

} // namespace halo2::native_campaign_camera_set_scripted_camera_fov
