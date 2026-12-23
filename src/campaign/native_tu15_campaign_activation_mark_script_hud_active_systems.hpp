#pragma once
// Pure native TU1.5 campaign activation domain constants for script HUD activation flag (11F5D0).
#include <cstdint>

namespace halo2::native_campaign_activation_mark_script_hud_active {

namespace globals {
inline constexpr std::uint32_t kScriptHudActiveFlag = 0x51dafcu;
} // namespace globals

namespace values {
inline constexpr std::uint32_t kActive = 1u;
} // namespace values

namespace campaign_activation_mark_script_hud_active {
enum class Outcome : unsigned {
    marked,
    branch_count,
};
} // namespace campaign_activation_mark_script_hud_active

} // namespace halo2::native_campaign_activation_mark_script_hud_active
