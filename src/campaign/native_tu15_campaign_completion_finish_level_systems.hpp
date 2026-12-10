#pragma once
// Native TU1.5 campaign/multiplayer level completion dispatcher (13B3C0).
// Records per-player campaign difficulty completion and triggers credits/advance,
// or initiates multiplayer end-of-game countdown for mode 2.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_finish_level {

struct GameGlobalsLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t game_mode;
    std::uint8_t pad1[0x20 - 0xc];
    std::uint32_t difficulty_level;
    std::uint8_t pad2[0x132 - 0x24];
    std::int16_t level_index;
    std::uint8_t pad3[0x1120 - 0x134];
    std::uint8_t is_active;
};
static_assert(offsetof(GameGlobalsLayout, game_mode) == 0x8u);
static_assert(offsetof(GameGlobalsLayout, difficulty_level) == 0x20u);
static_assert(offsetof(GameGlobalsLayout, level_index) == 0x132u);
static_assert(offsetof(GameGlobalsLayout, is_active) == 0x1120u);

inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;

struct campaign_completion_finish_level {
    enum class Access : unsigned {
        game_globals_read,
        is_active_read,
        game_mode_read,
        difficulty_read,
        level_index_read,
        loop_difficulty_read,
    };

    enum class Outcome : unsigned {
        inactive_or_other_mode,
        campaign_no_difficulty,
        campaign_recorded_all_players,
        multiplayer_end_tail,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        if (!port.check_globals(globals)) {
            port.finish_ret();
            return Outcome::inactive_or_other_mode;
        }
        const std::uint8_t active = std::uint8_t(memory.load8(is_active_read, globals + offsetof(GameGlobalsLayout, is_active)));
        if (!port.check_active(active)) {
            port.finish_ret();
            return Outcome::inactive_or_other_mode;
        }
        const std::uint32_t mode = memory.load32(game_mode_read, globals + offsetof(GameGlobalsLayout, game_mode));
        if (port.is_campaign(mode)) {
            port.check_self_eq(mode);
            const std::uint32_t diff = memory.load32(difficulty_read, globals + offsetof(GameGlobalsLayout, difficulty_level));
            const bool has_diff = port.begin_campaign(globals, diff);
            if (!has_diff) {
                port.end_campaign_no_diff();
                return Outcome::campaign_no_difficulty;
            }
            std::uint32_t diff_addr = globals + offsetof(GameGlobalsLayout, difficulty_level);
            std::uint32_t level_addr = globals + offsetof(GameGlobalsLayout, level_index);
            std::uint32_t player = port.begin_player_loop(level_addr);
            for (;;) {
                const std::uint16_t raw_level = std::uint16_t(memory.load16(level_index_read, level_addr));
                const std::uint32_t cur_diff = memory.load32(loop_difficulty_read, diff_addr);
                port.call_record_player(raw_level, cur_diff, player);
                if (!port.step_player_loop(player)) {
                    break;
                }
            }
            port.finish_campaign_recorded();
            return Outcome::campaign_recorded_all_players;
        }
        if (port.is_multiplayer(mode)) {
            port.tail_begin_mp_end();
            return Outcome::multiplayer_end_tail;
        }
        port.finish_ret();
        return Outcome::inactive_or_other_mode;
    }
};

} // namespace halo2::native_campaign_completion_finish_level
