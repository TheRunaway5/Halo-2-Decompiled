#pragma once
// Pure native TU1.5 campaign activation domain constants for Havok world handle reset (22C9C0).
#include <cstdint>

namespace halo2::native_campaign_activation_reset_havok_world_handle {

namespace globals {
inline constexpr std::uint32_t kHavokWorldHandlePtr = 0x52d688u;
inline constexpr std::uint32_t kHavokWorldActiveFlag = 0x47c904u;
} // namespace globals

namespace values {
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kCleared = 0u;
} // namespace values

namespace campaign_activation_reset_havok_world_handle {
enum class Outcome : unsigned {
    reset_complete,
    branch_count,
};
} // namespace campaign_activation_reset_havok_world_handle

} // namespace halo2::native_campaign_activation_reset_havok_world_handle
