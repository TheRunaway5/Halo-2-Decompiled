#pragma once
// Native TU1.5 dialogue team hostility check (217310).
// Determines whether a unit's team (AX) is non-allied / hostile relative to
// team 1: returns 0 for team 1, 1 for team -1, queries campaign allegiance
// bitfield via 0xC1E90([0x5020C4]+0xA4, (team<<4)+1) in campaign mode (1), or
// queries multiplayer team allegiance via 0x160A60(team, 1) in MP mode (2)
// (RET 0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_dialogue_team_hostile {

inline constexpr std::uint32_t game_options_global = 0x4f3218u;
inline constexpr std::uint32_t ai_globals_global = 0x5020c4u;
inline constexpr std::uint32_t ai_allegiance_table_offset = 0xa4u;
inline constexpr std::uint32_t player_team_id = 0x1u;
inline constexpr std::uint32_t invalid_team_id = 0xffffu;
inline constexpr std::uint32_t campaign_mode = 0x1u;
inline constexpr std::uint32_t multiplayer_mode = 0x2u;
inline constexpr std::uint32_t max_campaign_teams = 0x10u;

inline constexpr std::uint32_t campaign_allegiance_target = 0xc1e90u;
inline constexpr std::uint32_t mp_allegiance_target = 0x160a60u;

struct GameOptionsModeLayout {
    std::byte pad_00[0x8];
    std::uint32_t game_mode; // +0x08
};
static_assert(offsetof(GameOptionsModeLayout, game_mode) == 0x8u);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct dialogue_team_hostile {
    enum class Access : unsigned {
        game_options_ptr,
        game_mode_read,
        ai_globals_ptr,
    };

    enum class Outcome : unsigned {
        team_is_player,
        team_none,
        campaign_team_negative,
        campaign_team_oob,
        campaign_allied,
        campaign_hostile,
        mp_allied,
        mp_hostile,
        other_game_mode,
    };

    template<class Memory, class Frame>
    static Outcome check(Memory &memory, Frame &frame, std::uint32_t raw_eax) {
        using enum Access;

        if (frame.is_player_team(raw_eax)) {
            frame.return_zero();
            return Outcome::team_is_player;
        }
        if (frame.is_invalid_team(raw_eax)) {
            frame.return_one();
            return Outcome::team_none;
        }

        const std::uint32_t opts = memory.load32(game_options_ptr, game_options_global);
        const std::uint32_t mode = memory.load32(game_mode_read, at(opts, offsetof(GameOptionsModeLayout, game_mode)));
        if (frame.is_campaign_mode(mode)) {
            if (frame.is_team_negative(raw_eax)) {
                frame.return_one();
                return Outcome::campaign_team_negative;
            }
            if (frame.is_team_ge_limit(raw_eax)) {
                frame.return_one();
                return Outcome::campaign_team_oob;
            }
            frame.widen_team_to_edx(raw_eax);
            const std::uint32_t ai_globals = memory.load32(ai_globals_ptr, ai_globals_global);
            const bool allied = frame.call_campaign_allegiance(ai_globals);
            if (allied) {
                frame.return_zero();
                return Outcome::campaign_allied;
            }
            frame.return_one();
            return Outcome::campaign_hostile;
        }

        if (frame.is_mp_mode(mode)) {
            const bool allied = frame.call_mp_allegiance(raw_eax);
            if (allied) {
                frame.return_zero();
                return Outcome::mp_allied;
            }
            frame.return_one();
            return Outcome::mp_hostile;
        }

        frame.return_one();
        return Outcome::other_game_mode;
    }
};

} // namespace halo2::native_dialogue_team_hostile
