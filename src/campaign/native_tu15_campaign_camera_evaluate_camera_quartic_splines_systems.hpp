#pragma once
// Pure domain model for campaign camera quartic spline evaluation (173250).
#include <cstdint>

namespace halo2::native_campaign_camera_evaluate_camera_quartic_splines {

namespace globals {
inline constexpr std::uint32_t kCameraDtFloat = 0x4f64a0u;
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kDoubleOneConst = 0x46a1d0u;
inline constexpr std::uint32_t kQuarticScale4 = 0x46a100u;
inline constexpr std::uint32_t kQuarticScale3 = 0x46a120u;
inline constexpr std::uint32_t kQuarticScale2 = 0x46a0e4u;
inline constexpr std::uint32_t kQuarticScale1 = 0x46a11cu;
inline constexpr std::uint32_t kChannelCountsBase = 0x47529cu;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kChannelCount = 6u;
} // namespace layout

struct campaign_camera_evaluate_camera_quartic_splines {
    enum class Outcome : unsigned {
        evaluated_active_splines = 0,
        expired_zeroed = 1,
        expired_velocity_scaled = 2,
        expired_untouched = 3,
    };
};

} // namespace halo2::native_campaign_camera_evaluate_camera_quartic_splines
