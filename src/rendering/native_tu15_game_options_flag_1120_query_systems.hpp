#pragma once
// Native TU1.5 game options flag +0x1120 query (13B2E0).
// Pure logic: returns AL = 1 iff game_options ([0x4F3218]) is non-null and
// byte [game_options + 0x1120] is nonzero.
#include <cstddef>
#include <cstdint>

namespace halo2::native_game_options_flag_1120_query {

inline constexpr std::uint32_t game_options_global = 0x4f3218u;

struct GameOptions {
    std::uint8_t reserved[0x1120];
    std::uint8_t cache_pressure_flag;
};
static_assert(offsetof(GameOptions, cache_pressure_flag) == 0x1120u);

namespace game_options_flag_1120_query {

enum class Access : unsigned {
    game_options_ptr_read,
    flag_byte_read,
};

enum class Outcome : unsigned {
    null_options,
    flag_clear,
    flag_set,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_global);
    if (frame.clear_al_and_is_null(opts)) {
        frame.finish();
        return Outcome::null_options;
    }
    const std::uint8_t flag_b = memory.load8(flag_byte_read, opts + offsetof(GameOptions, cache_pressure_flag));
    const bool set = frame.test_flag_and_set_al(flag_b);
    frame.finish();
    return set ? Outcome::flag_set : Outcome::flag_clear;
}

} // namespace game_options_flag_1120_query
} // namespace halo2::native_game_options_flag_1120_query
