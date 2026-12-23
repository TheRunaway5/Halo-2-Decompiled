#pragma once
// Pure domain model for campaign director cinematic camera mode switch (158560).
#include <cstdint>

namespace halo2::native_campaign_camera_set_director_cinematic_mode {

namespace globals {
inline constexpr std::uint32_t kDirectorCinematicStatePtr = 0x4f5504u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kPlayerMappingGlobalsPtr = 0x4f54f0u;
inline constexpr std::uint32_t kPlayersDataTablePtr = 0x4f54f4u;
inline constexpr std::uint32_t kScriptedCameraGlobalsPtr = 0x51df6cu;
inline constexpr std::uint32_t kDirectorSlotFirst = 0x4f5526u;
inline constexpr std::uint32_t kDirectorSlotEnd = 0x4f5a26u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kDirectorSlotStride = 0x140u;
inline constexpr std::uint32_t kInvalidScaledSlot = 0xfffffec0u;
inline constexpr std::uint32_t kPlayerRecordStride = 0x21cu;
inline constexpr std::uint32_t kPlayerUnitHandleOffset = 0x2cu;
inline constexpr std::uint32_t kPlayersTableDataOffset = 0x44u;
inline constexpr std::uint32_t kScriptedCameraFuncAddr = 0x16f6a0u;
inline constexpr std::uint32_t kUnitCameraFuncAddr = 0x245ea0u;
inline constexpr std::uint32_t kDefaultCameraFuncAddr = 0x245400u;
} // namespace layout

inline constexpr std::uint32_t kClassifyDirectorModeTarget = 0x158340u;
inline constexpr std::uint32_t kInstallDirectorCameraTarget = 0x158900u;

struct campaign_camera_set_director_cinematic_mode {
    enum class Outcome : unsigned {
        enabled_cinematic_mode = 0,
        disabled_with_unit_camera = 1,
        disabled_with_default_camera = 2,
    };
};

} // namespace halo2::native_campaign_camera_set_director_cinematic_mode
