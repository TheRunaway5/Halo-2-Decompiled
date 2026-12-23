#pragma once
// Pure domain model for campaign camera relative basis vector scaling (144FF0).
#include <cstdint>

namespace halo2::native_campaign_camera_scale_relative_camera_basis {

inline constexpr std::uint32_t kInvertMatrixTarget = 0x144090u;
inline constexpr std::uint32_t kMultiplyMatrixTarget = 0x145560u;
inline constexpr std::uint32_t kMatrixToAxisAngleTarget = 0x144a60u;
inline constexpr std::uint32_t kExtractAxisAngleScaleTarget = 0x120150u;

struct campaign_camera_scale_relative_camera_basis {
    enum class Outcome : unsigned {
        scaled_vector = 0,
    };
};

} // namespace halo2::native_campaign_camera_scale_relative_camera_basis
