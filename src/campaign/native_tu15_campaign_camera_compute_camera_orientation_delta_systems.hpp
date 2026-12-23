#pragma once
// Pure domain model for campaign camera orientation delta computation (173A60).
#include <cstdint>

namespace halo2::native_campaign_camera_compute_camera_orientation_delta {

namespace globals {
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
} // namespace globals

inline constexpr std::uint32_t kScaleRelativeBasisTarget = 0x144ff0u;

struct campaign_camera_compute_camera_orientation_delta {
    enum class Outcome : unsigned {
        computed_orientation_delta = 0,
    };
};

} // namespace halo2::native_campaign_camera_compute_camera_orientation_delta
