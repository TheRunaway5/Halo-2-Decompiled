#pragma once
// Pure native TU1.5 campaign activation domain constants for AI difficulty sync (126830).
#include <cstdint>

namespace halo2::native_campaign_activation_sync_ai_campaign_difficulty {

namespace globals {
inline constexpr std::uint32_t kAiGlobalsPtr = 0x4f2964u;
inline constexpr std::uint32_t kCampaignDifficultyWord = 0x474c24u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kAiDifficultyOffset = 0x1248u;
} // namespace layout

namespace campaign_activation_sync_ai_campaign_difficulty {
enum class Outcome : unsigned {
    synced,
    branch_count,
};
} // namespace campaign_activation_sync_ai_campaign_difficulty

} // namespace halo2::native_campaign_activation_sync_ai_campaign_difficulty
