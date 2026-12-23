#pragma once
// Pure native TU1.5 campaign activation domain constants for zone set flag reset (3F2A0).
#include <cstdint>

namespace halo2::native_campaign_activation_clear_active_zone_set_flag {

namespace globals {
inline constexpr std::uint32_t kActiveZoneSetFlag = 0x515f18u;
} // namespace globals

namespace values {
inline constexpr std::uint32_t kCleared = 0u;
} // namespace values

namespace campaign_activation_clear_active_zone_set_flag {
enum class Outcome : unsigned {
    cleared,
    branch_count,
};
} // namespace campaign_activation_clear_active_zone_set_flag

} // namespace halo2::native_campaign_activation_clear_active_zone_set_flag
