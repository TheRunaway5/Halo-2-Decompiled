#pragma once
// Native TU1.5 AI team friendliness check (1E7880).
// Pure systems logic: returns false for invalid team (-1); in campaign mode
// (game_mode == 1) validates both team indices in [0, 16) and queries the
// 16x16 team-alliance bitset via C1E90; in multiplayer mode (game_mode == 2)
// delegates to 160A60 and negates its result; otherwise returns team_a == team_b.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_teams_friendly_check {

inline constexpr std::uint32_t game_globals_ptr = 0x4f3218u;
inline constexpr std::uint32_t ai_team_relations_ptr = 0x5020c4u;
inline constexpr std::uint32_t alliance_bitset_offset = 0xa4u;
inline constexpr std::uint32_t invalid_team = 0xffffu;
inline constexpr std::uint32_t mode_campaign = 1u;
inline constexpr std::uint32_t mode_multiplayer = 2u;
inline constexpr std::uint32_t max_campaign_teams = 0x10u;

struct GameGlobals {
    std::byte pad0[0x08];
    std::uint32_t game_mode;
};
static_assert(offsetof(GameGlobals, game_mode) == 0x08u);

enum class Access : unsigned {
    game_globals_load,
    game_mode_load,
    team_relations_load,
    count,
};

template<class Memory, class Frame>
void check_teams_friendly(Memory &memory, Frame &frame) {
    using enum Access;
    if (!frame.init_and_validate_teams()) {
        frame.finish_invalid();
        return;
    }

    const std::uint32_t globals = memory.load32(game_globals_load, game_globals_ptr);
    const std::uint32_t mode = memory.load32(game_mode_load, globals + offsetof(GameGlobals, game_mode));
    if (frame.is_campaign_mode(mode)) {
        if (!frame.teams_in_campaign_bounds()) {
            frame.finish_oob();
            return;
        }
        frame.sextend_team_a();
        const std::uint32_t relations = memory.load32(team_relations_load, ai_team_relations_ptr);
        frame.call_campaign_alliance_query(relations);
        return;
    }

    if (frame.is_multiplayer_mode(mode)) {
        frame.call_mp_team_query();
        return;
    }

    frame.finish_direct_equality();
}

} // namespace halo2::native_ai_teams_friendly_check
