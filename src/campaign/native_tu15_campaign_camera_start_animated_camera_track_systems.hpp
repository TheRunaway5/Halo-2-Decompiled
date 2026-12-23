#pragma once
// Pure domain model for campaign animated camera track startup (16EDD0).
#include <cstdint>

namespace halo2::native_campaign_camera_start_animated_camera_track {

namespace globals {
inline constexpr std::uint32_t kTagInstancesBase = 0x4f0414u;
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kGameTimeGlobalsPtr = 0x51df54u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kSecondsPerTick = 0x46a17cu;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;
inline constexpr std::uint16_t kAnimatedCameraMode = 0x3u;
inline constexpr std::uint32_t kObjectLookupTypeMask = 0x3u;
} // namespace layout

inline constexpr std::uint32_t kAnimChannelInitTarget = 0x1d3180u;
inline constexpr std::uint32_t kAnimChannelBindTarget = 0x1d3380u;
inline constexpr std::uint32_t kAnimGraphFindTarget = 0x1e5360u;
inline constexpr std::uint32_t kAnimGraphGetClipTarget = 0x1e3150u;
inline constexpr std::uint32_t kObjectTryAndGetTarget = 0xbcdf0u;
inline constexpr std::uint32_t kObjectHasValidModelTarget = 0x11e010u;
inline constexpr std::uint32_t kAnimChannelDestroyTarget = 0x1d3350u;

struct campaign_camera_start_animated_camera_track {
    enum class Outcome : unsigned {
        invalid_tag_index = 0,
        animation_not_found = 1,
        animation_clip_missing = 2,
        started_world_space = 3,
        started_attached_object = 4,
    };
};

} // namespace halo2::native_campaign_camera_start_animated_camera_track
