#pragma once
// Pure domain model for campaign camera collision segment raycast (174B60).
#include <cstdint>

namespace halo2::native_campaign_camera_raycast_camera_segment {

namespace layout {
inline constexpr std::uint32_t kDefaultCollisionFlags = 0x808c0fu;
inline constexpr std::uint32_t kFilteredCollisionFlags = 0x808c0du;
inline constexpr std::uint32_t kIgnoreObjectNone = 0xffffffffu;
inline constexpr std::uint16_t kInvalidBspIndex = 0xffffu;
} // namespace layout

inline constexpr std::uint32_t kCollisionTestVectorTarget = 0x16c620u;

struct campaign_camera_raycast_camera_segment {
    enum class Outcome : unsigned {
        missed_default_mask = 0,
        missed_filtered_mask = 1,
        hit_default_mask = 2,
        hit_filtered_mask = 3,
    };
};

} // namespace halo2::native_campaign_camera_raycast_camera_segment
