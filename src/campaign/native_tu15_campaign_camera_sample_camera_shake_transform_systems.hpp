#pragma once
// Pure domain model for campaign camera shake random transform sampling (157010).
#include <cstdint>

namespace halo2::native_campaign_camera_sample_camera_shake_transform {

namespace globals {
inline constexpr std::uint32_t kRandomSeedGlobalsPtr = 0x4f3cd8u;
inline constexpr std::uint32_t kFloatOne = 0x46a0d0u;
inline constexpr std::uint32_t kUnitSphereTableBase = 0x44b8e8u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kRandomSeedOffset = 0x4u;
inline constexpr std::uint32_t kLcgMultiplier = 0x19660du;
inline constexpr std::uint32_t kLcgIncrement = 0x3c6ef35fu;
inline constexpr std::uint32_t kUnitSphereTableCount = 0x402u;
} // namespace layout

struct campaign_camera_sample_camera_shake_transform {
    enum class Outcome : unsigned {
        no_shake = 0,
        rotation_only = 1,
        translation_only = 2,
        rotation_and_translation = 3,
    };
};

} // namespace halo2::native_campaign_camera_sample_camera_shake_transform
