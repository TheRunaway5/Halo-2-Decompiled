#pragma once
// Pure native TU1.5 campaign activation domain constants for damage effect slot reset (2282B0).
#include <cstdint>

namespace halo2::native_campaign_activation_reset_damage_effect_slots {

namespace globals {
inline constexpr std::uint32_t kDamageEffectSlotsPtr = 0x50ebf0u;
inline constexpr std::uint32_t kDamageEffectActiveFlag = 0x50ebf4u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kInitialFloatOffset = 8u;
inline constexpr std::uint32_t kSlotCount = 0x36u;
inline constexpr std::uint32_t kSlotStride = 0x10u;
inline constexpr std::uint32_t kActiveValue = 1u;
} // namespace layout

namespace campaign_activation_reset_damage_effect_slots {
enum class Outcome : unsigned {
    reset_complete,
    branch_count,
};
} // namespace campaign_activation_reset_damage_effect_slots

} // namespace halo2::native_campaign_activation_reset_damage_effect_slots
