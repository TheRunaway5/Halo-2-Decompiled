#pragma once
// Pure game logic for cinematic stop state reset, 13F560.
// Clears cinematic HUD/player/game-options/AI/subtitle/title flags, optionally
// zeroes and reinitializes the 0x3fc-byte camera block when [0x515EC0] != 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_stop_state_reset {

inline constexpr std::uint32_t hud_globals_ptr_global = 0x4eabc4u;
inline constexpr std::uint32_t players_globals_ptr_global = 0x4f54f0u;
inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t cinematic_globals_ptr_global = 0x51df50u;
inline constexpr std::uint32_t ai_globals_ptr_global = 0x5020a8u;
inline constexpr std::uint32_t camera_block_ptr_global = 0x515ec0u;
inline constexpr std::uint32_t unit_one_float_global = 0x46a0d0u;
inline constexpr std::uint32_t subtitle_globals_ptr_global = 0x515e2cu;
inline constexpr std::uint32_t title_globals_ptr_global = 0x51df6cu;
inline constexpr std::uint32_t skip_flag_global = 0x515ef5u;
inline constexpr std::uint32_t camera_zero_dword_count = 0xffu;

struct HudGlobals {
    std::uint8_t reserved_00[0x80];
    std::uint8_t flag_80;
    std::uint8_t flag_81;
};
static_assert(offsetof(HudGlobals, flag_80) == 0x80u);
static_assert(offsetof(HudGlobals, flag_81) == 0x81u);

struct PlayersGlobals {
    std::uint8_t reserved_00[0x6];
    std::uint8_t cinematic_flag;
};
static_assert(offsetof(PlayersGlobals, cinematic_flag) == 0x6u);

struct GameOptions {
    std::uint8_t reserved_00[0x11f8];
    std::uint8_t cinematic_active;
};
static_assert(offsetof(GameOptions, cinematic_active) == 0x11f8u);

struct CinematicGlobals {
    std::uint8_t reserved_00[0x4];
    std::uint8_t flag_04;
    std::uint8_t flag_05;
};
static_assert(offsetof(CinematicGlobals, flag_04) == 0x4u);
static_assert(offsetof(CinematicGlobals, flag_05) == 0x5u);

struct AiGlobals {
    std::uint8_t reserved_00[0x20];
    std::uint8_t enabled;
};
static_assert(offsetof(AiGlobals, enabled) == 0x20u);

struct CameraBlock {
    std::uint8_t reserved_00[0x180];
    std::uint32_t scale_180;
    std::uint32_t scale_184;
    std::uint32_t scale_188;
    std::uint32_t scale_18c;
    std::uint32_t bias_190;
    std::uint8_t reserved_194[0x264];
    std::uint32_t scale_3f8;
};
static_assert(offsetof(CameraBlock, scale_180) == 0x180u);
static_assert(offsetof(CameraBlock, scale_184) == 0x184u);
static_assert(offsetof(CameraBlock, scale_188) == 0x188u);
static_assert(offsetof(CameraBlock, scale_18c) == 0x18cu);
static_assert(offsetof(CameraBlock, bias_190) == 0x190u);
static_assert(offsetof(CameraBlock, scale_3f8) == 0x3f8u);

struct TitleGlobals {
    std::uint32_t reserved_00;
    std::uint32_t slot_04;
    std::uint32_t slot_08;
    std::uint32_t slot_0c;
    std::uint32_t slot_10;
};
static_assert(offsetof(TitleGlobals, slot_04) == 0x4u);
static_assert(offsetof(TitleGlobals, slot_10) == 0x10u);

namespace cinematic_stop_state_reset {

enum class Access : unsigned {
    hud_ptr_read,
    players_ptr_read,
    hud_flag81_write,
    hud_flag80_write,
    options_ptr_read,
    options_flag_write,
    cinematic_ptr_read,
    cinematic_flag04_write,
    players_flag06_write,
    ai_ptr_read,
    camera_ptr_read,
    ai_flag20_write,
    cinematic_flag05_write,
    unit_one_float_read,
    camera_zero_write,
    camera_scale_180_write,
    camera_scale_184_write,
    camera_scale_188_write,
    camera_scale_18c_write,
    camera_scale_3f8_write,
    camera_bias_190_write,
    subtitle_ptr_read,
    subtitle_flag00_write,
    title_ptr_read,
    title_slot_0_write,
    title_slot_1_write,
    title_slot_2_write,
    title_slot_3_write,
    skip_flag_write,
};

enum class Outcome : unsigned {
    reset_without_camera,
    reset_with_camera,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t hud_ptr = memory.load32(hud_ptr_read, hud_globals_ptr_global);
    const std::uint32_t players_ptr = memory.load32(players_ptr_read, players_globals_ptr_global);
    frame.zero_edx();
    memory.store8(hud_flag81_write, hud_ptr + offsetof(HudGlobals, flag_81), 0u);
    memory.store8(hud_flag80_write, hud_ptr + offsetof(HudGlobals, flag_80), 0u);

    const std::uint32_t options_ptr = memory.load32(options_ptr_read, game_options_ptr_global);
    memory.store8(options_flag_write, options_ptr + offsetof(GameOptions, cinematic_active), 0u);

    const std::uint32_t cinematic_ptr = memory.load32(cinematic_ptr_read, cinematic_globals_ptr_global);
    memory.store8(cinematic_flag04_write, cinematic_ptr + offsetof(CinematicGlobals, flag_04), 0u);
    memory.store8(players_flag06_write, players_ptr + offsetof(PlayersGlobals, cinematic_flag), 0u);

    const std::uint32_t ai_ptr = memory.load32(ai_ptr_read, ai_globals_ptr_global);
    frame.push_esi();
    const std::uint32_t camera_ptr = memory.load32(camera_ptr_read, camera_block_ptr_global);
    const bool has_camera = frame.check_camera_nonnull(camera_ptr);
    memory.store8(ai_flag20_write, ai_ptr + offsetof(AiGlobals, enabled), 1u);
    memory.store8(cinematic_flag05_write, cinematic_ptr + offsetof(CinematicGlobals, flag_05), 0u);

    Outcome outcome = Outcome::reset_without_camera;
    if (has_camera) {
        outcome = Outcome::reset_with_camera;
        const std::uint32_t one_bits = memory.load32(unit_one_float_read, unit_one_float_global);
        frame.begin_camera_zero(one_bits, camera_ptr, camera_zero_dword_count);
        const std::uint32_t step = frame.direction_step();
        std::uint32_t dst = camera_ptr;
        for (std::uint32_t i = 0; i < camera_zero_dword_count; ++i) {
            memory.store32(camera_zero_write, dst, 0u);
            dst += step;
        }
        memory.store32(camera_scale_180_write, camera_ptr + offsetof(CameraBlock, scale_180), one_bits);
        memory.store32(camera_scale_184_write, camera_ptr + offsetof(CameraBlock, scale_184), one_bits);
        memory.store32(camera_scale_188_write, camera_ptr + offsetof(CameraBlock, scale_188), one_bits);
        memory.store32(camera_scale_18c_write, camera_ptr + offsetof(CameraBlock, scale_18c), one_bits);
        memory.store32(camera_scale_3f8_write, camera_ptr + offsetof(CameraBlock, scale_3f8), one_bits);
        const std::uint32_t zero_bits = frame.zero_xmm0();
        memory.store32(camera_bias_190_write, camera_ptr + offsetof(CameraBlock, bias_190), zero_bits);
        frame.pop_edi();
    }

    const std::uint32_t subtitle_ptr = memory.load32(subtitle_ptr_read, subtitle_globals_ptr_global);
    memory.store8(subtitle_flag00_write, subtitle_ptr, 0u);

    const std::uint32_t title_ptr = memory.load32(title_ptr_read, title_globals_ptr_global);
    const std::uint32_t title_slots = frame.prepare_title_slots(title_ptr);
    memory.store32(title_slot_0_write, title_slots + 0x0u, 0u);
    memory.store32(title_slot_1_write, title_slots + 0x4u, 0u);
    memory.store32(title_slot_2_write, title_slots + 0x8u, 0u);
    memory.store32(title_slot_3_write, title_slots + 0xcu, 0u);
    memory.store8(skip_flag_write, skip_flag_global, 0u);
    frame.finish();
    return outcome;
}

} // namespace cinematic_stop_state_reset
} // namespace halo2::native_cinematic_stop_state_reset
