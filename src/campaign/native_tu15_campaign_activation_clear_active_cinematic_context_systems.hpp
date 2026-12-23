#pragma once
// Pure native TU1.5 campaign activation domain constants for cinematic context clear (2255F0).
#include <cstdint>

namespace halo2::native_campaign_activation_clear_active_cinematic_context {

namespace globals {
inline constexpr std::uint32_t kActiveCinematicContext = 0x48b8fcu;
} // namespace globals

namespace values {
inline constexpr std::uint32_t kCleared = 0u;
} // namespace values

namespace campaign_activation_clear_active_cinematic_context {
enum class Outcome : unsigned {
    already_clear,
    cleared,
    branch_count,
};
} // namespace campaign_activation_clear_active_cinematic_context

} // namespace halo2::native_campaign_activation_clear_active_cinematic_context
