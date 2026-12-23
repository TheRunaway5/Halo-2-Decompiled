#pragma once
// Pure domain model for campaign player camera update loop (1720E0).
#include <cstdint>

namespace halo2::native_campaign_camera_update_player_cameras {

namespace globals {
inline constexpr std::uint32_t kCameraTimeScale = 0x475288u;
inline constexpr std::uint32_t kCameraDtFloat = 0x4f64a0u;
inline constexpr std::uint32_t kCameraDtZeroConst = 0x46a0e8u;
inline constexpr std::uint32_t kPlayerMappingGlobalsPtr = 0x4f54f0u;
inline constexpr std::uint32_t kCameraPosFirstSlot = 0x4f655cu;
inline constexpr std::uint32_t kCameraPosEndSlot = 0x4f72bcu;
inline constexpr std::uint32_t kCurrentBspIndexWord = 0x474c24u;
inline constexpr std::uint32_t kCollisionBspPtr = 0x4ecc0cu;
inline constexpr std::uint32_t kStructureBspPtr = 0x4ecc18u;
inline constexpr std::uint32_t kCinematicGlobalsPtr = 0x51df50u;
inline constexpr std::uint32_t kForceFullPvsFlagByte = 0x4f7204u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kCameraSlotStride = 0x358u;
inline constexpr std::uint32_t kInvalidScaledIndex = 0xfffffca8u;
inline constexpr std::uint32_t kPlayerUserStartOffset = 0xcu;
inline constexpr std::uint32_t kBspLeavesPtrOffset = 0x30u;
inline constexpr std::uint32_t kCinematicActiveByteOffset = 0x5u;
} // namespace layout

inline constexpr std::uint32_t kStepCameraModeTarget = 0x1723d0u;
inline constexpr std::uint32_t kTickControllerTarget = 0x172cf0u;
inline constexpr std::uint32_t kResolveCollisionTarget = 0x173e30u;
inline constexpr std::uint32_t kApplyCameraShakeTarget = 0x171a50u;
inline constexpr std::uint32_t kBspFindLeafTarget = 0x14cdb0u;
inline constexpr std::uint32_t kActivateClusterPvsTarget = 0x3f440u;
inline constexpr std::uint32_t kActivateClusterIncrementalTarget = 0x3f4f0u;

struct campaign_camera_update_player_cameras {
    enum class Outcome : unsigned {
        no_active_players = 0,
        updated_cinematic_suppressed = 1,
        updated_pvs_full = 2,
        updated_pvs_incremental = 3,
    };
};

} // namespace halo2::native_campaign_camera_update_player_cameras
