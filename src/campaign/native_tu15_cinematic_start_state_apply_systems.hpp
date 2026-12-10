#pragma once
// Native TU1.5 cinematic start state transition (13EAD0).
// Sets cinematic active flags across player/HUD/cinematic/sound/game_options
// globals, clears projectiles via run_fd190, and sets final cinematic markers.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_start_state_apply {

inline constexpr std::uint32_t hud_globals_ptr_global = 0x4eabc4u;
inline constexpr std::uint32_t ai_globals_ptr_global = 0x5020a8u;
inline constexpr std::uint32_t players_globals_ptr_global = 0x4f54f0u;
inline constexpr std::uint32_t cinematic_globals_ptr_global = 0x51df50u;
inline constexpr std::uint32_t subtitle_globals_ptr_global = 0x515e2cu;
inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t sound_globals_ptr_global = 0x4f9b58u;
inline constexpr std::uint32_t cinematic_skip_flag_global = 0x515ef5u;
inline constexpr std::uint32_t clear_projectiles_target = 0xfd190u;

struct cinematic_start_state_apply {
    enum class Access : unsigned {
        hud_ptr_read,
        ai_ptr_read,
        hud_flag81_write,
        hud_flag80_write,
        players_ptr_read,
        players_flag06_write,
        cinematic_ptr_read,
        ai_flag20_write,
        cinematic_flag04_write,
        cinematic_flag05_write,
        subtitle_ptr_read,
        game_options_ptr_read,
        sound_ptr_read,
        subtitle_flag00_write,
        options_flag11f8_write,
        sound_flag240_write,
        skip_flag_write,
    };

    enum class Outcome : unsigned {
        started,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t hud = memory.load32(hud_ptr_read, hud_globals_ptr_global);
        const std::uint32_t ai = memory.load32(ai_ptr_read, ai_globals_ptr_global);
        frame.push_ebx_set_one();
        memory.store8(hud_flag81_write, hud + 0x81u, 1u);
        memory.store8(hud_flag80_write, hud + 0x80u, 1u);

        const std::uint32_t players = memory.load32(players_ptr_read, players_globals_ptr_global);
        memory.store8(players_flag06_write, players + 0x06u, 1u);

        const std::uint32_t cg = memory.load32(cinematic_ptr_read, cinematic_globals_ptr_global);
        memory.store8(ai_flag20_write, ai + 0x20u, 0u);
        memory.store8(cinematic_flag04_write, cg + 0x04u, 1u);
        memory.store8(cinematic_flag05_write, cg + 0x05u, 1u);

        frame.call_clear_projectiles(clear_projectiles_target);

        const std::uint32_t sub = memory.load32(subtitle_ptr_read, subtitle_globals_ptr_global);
        const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_ptr_global);
        const std::uint32_t snd = memory.load32(sound_ptr_read, sound_globals_ptr_global);
        memory.store8(subtitle_flag00_write, sub + 0x00u, 1u);
        memory.store8(options_flag11f8_write, opts + 0x11f8u, 1u);
        memory.store8(sound_flag240_write, snd + 0x240u, 1u);
        memory.store8(skip_flag_write, cinematic_skip_flag_global, 0u);

        frame.finish();
        return Outcome::started;
    }
};

} // namespace halo2::native_cinematic_start_state_apply
