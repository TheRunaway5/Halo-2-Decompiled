#pragma once
// Pure native TU1.5 campaign activation domain constants for HS globals reset and lock (D7370).
#include <cstdint>

namespace halo2::native_campaign_activation_reset_hs_globals_and_lock {

namespace globals {
inline constexpr std::uint32_t kLockTagAddress = 0x45ef94u;
inline constexpr std::uint32_t kHsGlobalsStatePtr = 0x51df50u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kActiveFlagOffset = 5u;
inline constexpr std::uint32_t kInitializedFlagOffset = 7u;
} // namespace layout

inline constexpr std::uint32_t kAcquireLockTarget = 0x1f1880u;
inline constexpr std::uint32_t kResetHsGlobalsTarget = 0xd7b80u;
inline constexpr std::uint32_t kReleaseLockTarget = 0x1f1900u;

namespace campaign_activation_reset_hs_globals_and_lock {
enum class Outcome : unsigned {
    null_state_reset,
    inactive_flag_reset,
    uninitialized_flag_reset,
    already_active_skip_reset,
    branch_count,
};
} // namespace campaign_activation_reset_hs_globals_and_lock

} // namespace halo2::native_campaign_activation_reset_hs_globals_and_lock
