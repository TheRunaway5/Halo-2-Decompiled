#pragma once
// Pure native TU1.5 campaign activation domain constants for sky fog parameter scaling (219300).
#include <cstdint>

namespace halo2::native_campaign_activation_scale_sky_fog_parameters {

namespace globals {
inline constexpr std::uint32_t kSkyFogGlobalsPtr = 0x52be68u;
inline constexpr std::uint32_t kScaleFactorAddress = 0x46a2fcu;
inline constexpr std::uint32_t kScaledSecondaryOut = 0x505e88u;
inline constexpr std::uint32_t kScaledPrimaryOut = 0x505e84u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kPrimaryFieldOffset = 4u;
inline constexpr std::uint32_t kSecondaryFieldOffset = 8u;
} // namespace layout

namespace campaign_activation_scale_sky_fog_parameters {
enum class Outcome : unsigned {
    scaled,
    branch_count,
};
} // namespace campaign_activation_scale_sky_fog_parameters

} // namespace halo2::native_campaign_activation_scale_sky_fog_parameters
