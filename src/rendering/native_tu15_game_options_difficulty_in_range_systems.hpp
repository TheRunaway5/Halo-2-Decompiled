#pragma once
// Native TU1.5 game options mode range check (13B320).
// Pure logic: returns AL = 1 iff signed int8 [game_options + 0xC] is within
// [2, 5].
#include <cstddef>
#include <cstdint>

namespace halo2::native_game_options_difficulty_in_range {

inline constexpr std::uint32_t game_options_global = 0x4f3218u;
inline constexpr std::uint32_t min_mode_value = 2u;
inline constexpr std::uint32_t max_mode_value = 5u;

struct GameOptions {
    std::uint8_t reserved[0xc];
    std::int8_t session_mode;
};
static_assert(offsetof(GameOptions, session_mode) == 0xcu);

namespace game_options_difficulty_in_range {

enum class Access : unsigned {
    game_options_ptr_read,
    session_mode_read,
};

enum class Outcome : unsigned {
    below_min,
    above_max,
    in_range,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_global);
    const std::uint8_t mode8 = memory.load8(session_mode_read, opts + offsetof(GameOptions, session_mode));
    const Outcome out = frame.classify_mode(mode8, min_mode_value, max_mode_value);
    frame.finish();
    return out;
}

} // namespace game_options_difficulty_in_range
} // namespace halo2::native_game_options_difficulty_in_range
