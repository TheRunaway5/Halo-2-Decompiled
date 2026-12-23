#pragma once
// Pure domain model for campaign camera shake accumulation (157220).
#include <cstdint>

namespace halo2::native_campaign_camera_accumulate_camera_shake {

namespace globals {
inline constexpr std::uint32_t kCameraShakeGlobalsPtr = 0x51df5cu;
inline constexpr std::uint32_t kIdentityTransformPtr = 0x474d30u;
inline constexpr std::uint32_t kDefaultUpPtr = 0x474d10u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kInvUint16Scale = 0x46a160u;
inline constexpr std::uint32_t kFloatTwo = 0x46a11cu;
inline constexpr std::uint32_t kUint32SignBias = 0x46a0c8u;
inline constexpr std::uint32_t kRandomSeedGlobalsPtr = 0x4f3cd8u;
inline constexpr std::uint32_t kRumbleGlobalsPtr = 0x50ebf8u;
inline constexpr std::uint32_t kGameTimeGlobalsPtr = 0x51df54u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kInvalidPlayer = 0xffffffffu;
inline constexpr std::uint32_t kTransformDwordCount = 0xdu;
inline constexpr std::uint32_t kLcgMultiplier = 0x19660du;
inline constexpr std::uint32_t kLcgIncrement = 0x3c6ef35fu;
inline constexpr std::uint32_t kRumblePlayerStride = 0x88u;
} // namespace layout

inline constexpr std::uint32_t kEulerToMatrixTarget = 0x1447e0u;
inline constexpr std::uint32_t kEvalFalloffCurveTarget = 0x17f8a0u;
inline constexpr std::uint32_t kMultiplyMatrixTarget = 0x145560u;
inline constexpr std::uint32_t kEvalPeriodicWaveTarget = 0x17f790u;
inline constexpr std::uint32_t kSampleShakeTransformTarget = 0x157010u;

struct campaign_camera_accumulate_camera_shake {
    enum class Outcome : unsigned {
        invalid_player = 0,
        applied_global_shake = 1,
        applied_no_per_player_shake = 2,
        applied_per_player_shake = 3,
    };
};

} // namespace halo2::native_campaign_camera_accumulate_camera_shake
