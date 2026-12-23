#pragma once
// Pure domain model for campaign camera spline coefficient solver (172D70).
#include <cstdint>

namespace halo2::native_campaign_camera_solve_camera_spline_coefficients {

namespace globals {
inline constexpr std::uint32_t kCameraDtFloat = 0x4f64a0u;
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kChannelCountsBase = 0x47529cu;
inline constexpr std::uint32_t kCoeffConstA = 0x46a10cu;
inline constexpr std::uint32_t kCoeffConstB = 0x46a0e4u;
inline constexpr std::uint32_t kCoeffConstC = 0x46a0ccu;
inline constexpr std::uint32_t kCoeffConstD = 0x46a108u;
inline constexpr std::uint32_t kCoeffConstE = 0x46a2b8u;
inline constexpr std::uint32_t kCoeffConstF = 0x46a110u;
inline constexpr std::uint32_t kCoeffConstG = 0x46a120u;
inline constexpr std::uint32_t kCoeffConstH = 0x46a128u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint16_t kChannelCount = 6u;
} // namespace layout

inline constexpr std::uint32_t kPrepareCameraSlotTarget = 0x175380u;

struct campaign_camera_solve_camera_spline_coefficients {
    enum class Outcome : unsigned {
        all_channels_skipped = 0,
        solved_standard = 1,
        solved_with_channel0_bias = 2,
    };
};

} // namespace halo2::native_campaign_camera_solve_camera_spline_coefficients
