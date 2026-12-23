#pragma once
// Pure domain model for campaign camera quintic spline integration (173490).
#include <cstdint>

namespace halo2::native_campaign_camera_integrate_camera_quintic_splines {

namespace globals {
inline constexpr std::uint32_t kCameraDtFloat = 0x4f64a0u;
inline constexpr std::uint32_t kCameraSlotsBase = 0x4f64a4u;
inline constexpr std::uint32_t kInputChannelCountsBase = 0x475290u;
inline constexpr std::uint32_t kDeltaChannelCountsBase = 0x47529cu;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kOrthoTolerance = 0x46a180u;
inline constexpr std::uint32_t kNormEpsilon = 0x46a0ecu;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint16_t kChannelCount = 6u;
inline constexpr std::uint16_t kOrientationChannelIndex = 5u;
inline constexpr std::uint32_t kFloatExponentMask = 0x7f800000u;
} // namespace layout

inline constexpr std::uint32_t kRotateBasisTarget = 0x173bd0u;

struct campaign_camera_integrate_camera_quintic_splines {
    enum class Outcome : unsigned {
        snapped_and_orthonormal = 0,
        splined_and_orthonormal = 1,
        reorthogonalized = 2,
    };
};

} // namespace halo2::native_campaign_camera_integrate_camera_quintic_splines
