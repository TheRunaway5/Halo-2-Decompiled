#pragma once
// Pure domain model for campaign cinematic camera object lookup (16F110).
#include <cstdint>

namespace halo2::native_campaign_camera_get_cinematic_camera_object {

namespace globals {
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kEnabledByteOffset = 0x0u;
inline constexpr std::uint32_t kModeWordOffset = 0x2u;
inline constexpr std::uint32_t kAttachedObjectHandleOffset = 0x3cu;
inline constexpr std::uint16_t kObjectCameraMode = 0x4u;
inline constexpr std::uint32_t kObjectLookupTypeMask = 0x3u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
} // namespace layout

inline constexpr std::uint32_t kObjectTryAndGetTarget = 0xbcdf0u;

struct campaign_camera_get_cinematic_camera_object {
    enum class Outcome : unsigned {
        camera_inactive = 0,
        non_object_mode = 1,
        object_missing = 2,
        object_resolved = 3,
    };
};

} // namespace halo2::native_campaign_camera_get_cinematic_camera_object
