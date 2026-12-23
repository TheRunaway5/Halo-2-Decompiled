#pragma once
// Pure domain model for campaign camera cubic spline evaluation (173050).
#include <cstdint>

namespace halo2::native_campaign_camera_evaluate_camera_cubic_splines {

namespace globals {
inline constexpr std::uint32_t kCameraDtFloat = 0x4f64a0u;
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kCoeffCubicScale = 0x46a118u;
inline constexpr std::uint32_t kCoeffQuadScale = 0x46a124u;
inline constexpr std::uint32_t kCoeffLinearScale = 0x46a10cu;
inline constexpr std::uint32_t kCoeffConstScale = 0x46a11cu;
inline constexpr std::uint32_t kChannelCountsBase = 0x47529cu;
inline constexpr std::uint32_t kChannelThresholdsBase = 0x44eab8u;
inline constexpr std::uint32_t kChannelThresholdsEnd = 0x44ead0u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kTimersOffset = 0x9cu;
inline constexpr std::uint32_t kOutValuesOffset = 0x1b4u;
inline constexpr std::uint32_t kCoeffAOffset = 0x1e8u;
inline constexpr std::uint32_t kCoeffBOffset = 0x21cu;
inline constexpr std::uint32_t kCoeffCOffset = 0x250u;
inline constexpr std::uint32_t kCoeffDOffset = 0x284u;
inline constexpr std::uint32_t kChannelCount = 6u;
} // namespace layout

struct campaign_camera_evaluate_camera_cubic_splines {
    enum class Outcome : unsigned {
        all_expired_zeroed = 0,
        evaluated_within_bounds = 1,
        evaluated_threshold_clamped = 2,
    };
};

} // namespace halo2::native_campaign_camera_evaluate_camera_cubic_splines
