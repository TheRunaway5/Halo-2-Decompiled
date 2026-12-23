#pragma once
// Pure domain model for campaign camera axis-angle basis rotation (173BD0).
#include <cstdint>

namespace halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle {

namespace globals {
inline constexpr std::uint32_t kMinAngleEpsilon = 0x46a0ecu;
inline constexpr std::uint32_t kZeroFloatConst = 0x46a0e8u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
} // namespace globals

struct campaign_camera_rotate_camera_basis_by_axis_angle {
    enum class Outcome : unsigned {
        below_epsilon_unchanged = 0,
        zero_angle_unchanged = 1,
        rotated_basis = 2,
    };
};

} // namespace halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle
