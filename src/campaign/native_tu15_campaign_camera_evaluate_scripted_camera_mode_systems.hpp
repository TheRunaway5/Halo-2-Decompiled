#pragma once
// Pure domain model for campaign scripted camera mode evaluator (16F6A0).
#include <cstdint>

namespace halo2::native_campaign_camera_evaluate_scripted_camera_mode {

namespace globals {
inline constexpr std::uint32_t kGameTimeGlobalsPtr = 0x51df54u;
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kCinematicGlobalsPtr = 0x51df50u;
inline constexpr std::uint32_t kDefaultFovRadians = 0x55d6e4u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kDefaultForwardPtr = 0x474d08u;
inline constexpr std::uint32_t kDefaultLeftPtr = 0x474d0cu;
inline constexpr std::uint32_t kDefaultUpPtr = 0x474d10u;
inline constexpr std::uint32_t kZeroPointPtr = 0x474ce8u;
inline constexpr std::uint32_t kModeJumpTable = 0x16fd30u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kCasePoint = 0x16f6f4u;
inline constexpr std::uint32_t kCaseSpline = 0x16fa29u;
inline constexpr std::uint32_t kCaseAnimated = 0x16fbf2u;
inline constexpr std::uint32_t kCaseObject = 0x16fc79u;
} // namespace layout

inline constexpr std::uint32_t kObjectTryAndGetTarget = 0xbcdf0u;
inline constexpr std::uint32_t kCopyObjectCameraBlockTarget = 0x16f550u;
inline constexpr std::uint32_t kEvalSplineFractionTarget = 0x16ecb0u;
inline constexpr std::uint32_t kBuildBasisMatrixTarget = 0x145810u;
inline constexpr std::uint32_t kMatrixToQuatTarget = 0x144a60u;
inline constexpr std::uint32_t kSlerpQuatTarget = 0x1203d0u;
inline constexpr std::uint32_t kQuatToMatrixTarget = 0x144910u;
inline constexpr std::uint32_t kEvaluateAnimatedPoseTarget = 0x16fe00u;
inline constexpr std::uint32_t kGetCinematicObjectTarget = 0x16f110u;
inline constexpr std::uint32_t kEvalObjectCameraTarget = 0x2453d0u;
inline constexpr std::uint32_t kFinalizeCameraTarget = 0x175380u;

struct campaign_camera_evaluate_scripted_camera_mode {
    enum class Outcome : unsigned {
        mode_unknown = 0,
        mode_point_world = 1,
        mode_point_attached = 2,
        mode_spline_interpolated = 3,
        mode_animated_evaluated = 4,
        mode_object_evaluated = 5,
    };
};

} // namespace halo2::native_campaign_camera_evaluate_scripted_camera_mode
