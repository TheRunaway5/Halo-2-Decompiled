#pragma once
// Pure domain model for campaign animated camera pose evaluation (16FE00).
#include <cstdint>

namespace halo2::native_campaign_camera_evaluate_animated_camera_pose {

namespace globals {
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kTagInstancesBase = 0x4f0414u;
inline constexpr std::uint32_t kObjectHeaderTablePtr = 0x4ecbd0u;
inline constexpr std::uint32_t kGameTimeGlobalsPtr = 0x51df54u;
inline constexpr std::uint32_t kSecondsPerTick = 0x46a17cu;
inline constexpr std::uint32_t kDefaultForwardVecPtr = 0x474ce8u;
inline constexpr std::uint32_t kScenarioTagPtr = 0x4ecc20u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kObjectLookupTypeMask = 0x3u;
inline constexpr std::uint32_t kTransformDwordCount = 0xdu;
inline constexpr std::uint32_t kScenarioFlagsPtrOffset = 0x1e4u;
inline constexpr std::uint32_t kScenarioFlagStride = 0x38u;
} // namespace layout

inline constexpr std::uint32_t kAnimChannelInitTarget = 0x1d3180u;
inline constexpr std::uint32_t kAnimChannelBindTarget = 0x1d3380u;
inline constexpr std::uint32_t kAnimGraphFindTarget = 0x1e5360u;
inline constexpr std::uint32_t kAnimGraphGetClipTarget = 0x1e3150u;
inline constexpr std::uint32_t kObjectTryAndGetTarget = 0xbcdf0u;
inline constexpr std::uint32_t kObjectHasValidModelTarget = 0x11e010u;
inline constexpr std::uint32_t kAnimSampleNodeTarget = 0x1d4200u;
inline constexpr std::uint32_t kVectorIsZeroTarget = 0x1751b0u;
inline constexpr std::uint32_t kBasisFromForwardTarget = 0x11fa50u;
inline constexpr std::uint32_t kBuildFlagTransformTarget = 0x144bf0u;
inline constexpr std::uint32_t kMultiplyMatrixTarget = 0x145560u;
inline constexpr std::uint32_t kAnimChannelDestroyTarget = 0x1d3350u;

struct campaign_camera_evaluate_animated_camera_pose {
    enum class Outcome : unsigned {
        animation_not_found = 0,
        evaluated_game_time_no_flag = 1,
        evaluated_object_anim_no_flag = 2,
        evaluated_with_fallback_dir_and_flag = 3,
    };
};

} // namespace halo2::native_campaign_camera_evaluate_animated_camera_pose
