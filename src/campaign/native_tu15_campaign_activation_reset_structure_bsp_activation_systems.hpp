#pragma once
// Pure native TU1.5 campaign activation domain constants for structure BSP activation reset (22680).
#include <cstdint>

namespace halo2::native_campaign_activation_reset_structure_bsp_activation {

inline constexpr std::uint32_t kInitPortalClustersTarget = 0x15b50u;
inline constexpr std::uint32_t kResetClusterVisibilityTarget = 0x1e1a0u;
inline constexpr std::uint32_t kResetLightVolumesTarget = 0x36aa0u;

namespace campaign_activation_reset_structure_bsp_activation {
enum class Outcome : unsigned {
    reset_complete,
    branch_count,
};
} // namespace campaign_activation_reset_structure_bsp_activation

} // namespace halo2::native_campaign_activation_reset_structure_bsp_activation
