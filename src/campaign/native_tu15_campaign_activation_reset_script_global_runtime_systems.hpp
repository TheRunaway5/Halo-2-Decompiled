#pragma once
// Pure native TU1.5 campaign activation domain constants for script global runtime reset (11E550).
#include <cstdint>

namespace halo2::native_campaign_activation_reset_script_global_runtime {

namespace globals {
inline constexpr std::uint32_t kScriptGlobalRuntimeBase = 0x505e90u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kClearDwordCount = 0x343u;
inline constexpr std::uint32_t kInitializedFlag = 1u;
} // namespace layout

inline constexpr std::uint32_t kPostResetTarget = 0x219f90u;

namespace campaign_activation_reset_script_global_runtime {
enum class Outcome : unsigned {
    cleared_forward,
    cleared_backward,
    branch_count,
};
} // namespace campaign_activation_reset_script_global_runtime

} // namespace halo2::native_campaign_activation_reset_script_global_runtime
