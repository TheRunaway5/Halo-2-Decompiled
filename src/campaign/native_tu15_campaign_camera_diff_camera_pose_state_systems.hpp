#pragma once
// Pure domain model for campaign camera pose state differencing (173A10).
#include <cstdint>

namespace halo2::native_campaign_camera_diff_camera_pose_state {

namespace layout {
inline constexpr std::uint32_t kScalarChannelCount = 0xau;
inline constexpr std::uint32_t kBasisDiffIterations = 0x1u;
inline constexpr std::uint32_t kBasisUpOffset = 0xcu;
inline constexpr std::uint32_t kBasisStride = 0x18u;
inline constexpr std::uint32_t kOutBasisStride = 0xcu;
} // namespace layout

inline constexpr std::uint32_t kComputeOrientationDeltaTarget = 0x173a60u;

struct campaign_camera_diff_camera_pose_state {
    enum class Outcome : unsigned {
        diffed_pose_state = 0,
    };
};

} // namespace halo2::native_campaign_camera_diff_camera_pose_state
