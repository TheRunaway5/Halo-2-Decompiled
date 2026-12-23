#pragma once
// Pure native TU1.5 campaign activation domain constants for map subsystem disposal (13A880).
#include <cstdint>

namespace halo2::native_campaign_activation_dispose_map_subsystems {

namespace globals {
inline constexpr std::uint32_t kSubsystemTableLastDisposeSlot = 0x44b850u;
inline constexpr std::uint32_t kSubsystemTableFirstDisposeSlot = 0x44aee4u;
inline constexpr std::uint32_t kMapRuntimeStatePtr = 0x4f3218u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kSubsystemEntryStride = 0x24u;
inline constexpr std::uint32_t kMapLoadedSentinelOffset = 2u;
inline constexpr std::uint32_t kInvalidMapSentinel = 0xffffu;
} // namespace layout

namespace campaign_activation_dispose_map_subsystems {
enum class Outcome : unsigned {
    all_null_callbacks,
    invoked_callbacks,
    branch_count,
};
} // namespace campaign_activation_dispose_map_subsystems

} // namespace halo2::native_campaign_activation_dispose_map_subsystems
