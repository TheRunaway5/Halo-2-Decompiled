#pragma once
// Pure domain model for campaign scripted camera point configuration (16F150).
#include <cstdint>

namespace halo2::native_campaign_camera_set_scripted_camera_point {

namespace globals {
inline constexpr std::uint32_t kScenarioTagPtr = 0x4ecc20u;
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kGameTimeGlobalsPtr = 0x51df54u;
inline constexpr std::uint32_t kSecondsPerTick = 0x46a17cu;
inline constexpr std::uint32_t kAttachModeJumpTable = 0x16f33cu;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kScenarioCameraPointCountOffset = 0x1e8u;
inline constexpr std::uint32_t kScenarioCameraPointPtrOffset = 0x1ecu;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kCameraUpdateEpsilonBits = 0x38d1b717u;
inline constexpr std::uint32_t kAttachCaseLocalOffset = 0x16f21bu;
inline constexpr std::uint32_t kAttachCaseWorldOnly = 0x16f247u;
inline constexpr std::uint32_t kAttachCaseTransform = 0x16f265u;
inline constexpr std::uint32_t kAttachCaseRelativeBasis = 0x16f29cu;
} // namespace layout

inline constexpr std::uint32_t kEulerToBasisTarget = 0x120920u;
inline constexpr std::uint32_t kCopyObjectCameraBlockTarget = 0x16f550u;
inline constexpr std::uint32_t kTransformVectorInverseTarget = 0x145140u;
inline constexpr std::uint32_t kTransformPointTarget = 0x145070u;
inline constexpr std::uint32_t kNormalizeBasisTarget = 0x30bd0u;
inline constexpr std::uint32_t kResetDirectorCameraTarget = 0x157fe0u;
inline constexpr std::uint32_t kUpdatePlayerCamerasTarget = 0x1720e0u;

struct campaign_camera_set_scripted_camera_point {
    enum class Outcome : unsigned {
        negative_index = 0,
        index_out_of_range = 1,
        world_space_point = 2,
        attached_mode_a = 3,
        attached_mode_b = 4,
        attached_mode_c = 5,
    };
};

} // namespace halo2::native_campaign_camera_set_scripted_camera_point
