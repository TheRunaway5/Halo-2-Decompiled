#pragma once
// Native TU1.5 cinematic globals map-reset helper (13EA40).
// Zeroes all 9 dwords of cinematic_globals ([0x51DF50]), sets the four
// chapter/title indices (+0x08..+0x14) to -1, and if game_mode
// ([game_options+8] == 1, campaign) sets [cinematic_globals+4] = 1 (byte)
// and [cinematic_globals+0] = 1.0f ([0x46A0D0]).
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_globals_reset_for_map {

inline constexpr std::uint32_t cinematic_globals_ptr_global = 0x51df50u;
inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;

inline constexpr std::uint32_t game_mode_campaign = 1u;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;

struct GameOptionsLayout {
    std::byte pad_00[0x08u];
    std::uint32_t game_mode; // +0x08
};
static_assert(offsetof(GameOptionsLayout, game_mode) == 0x08u);

struct CinematicGlobalsLayout {
    float letterbox_amount;   // +0x00
    std::uint8_t show_letterbox; // +0x04
    std::byte pad_05[0x03u];
    std::uint32_t title_ids[4];  // +0x08..+0x17
    std::uint32_t tail[3];       // +0x18..+0x23
};
static_assert(offsetof(CinematicGlobalsLayout, letterbox_amount) == 0x00u);
static_assert(offsetof(CinematicGlobalsLayout, show_letterbox) == 0x04u);
static_assert(offsetof(CinematicGlobalsLayout, title_ids) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct cinematic_globals_reset_for_map {
    enum class Access : unsigned {
        globals_ptr_read,
        zero_00_write,
        zero_04_write,
        zero_08_write,
        zero_0c_write,
        zero_10_write,
        zero_14_write,
        zero_18_write,
        zero_1c_write,
        zero_20_write,
        inv_08_write,
        inv_0c_write,
        inv_10_write,
        inv_14_write,
        game_options_ptr_read,
        game_mode_read,
        unit_one_read,
        show_letterbox_write,
        letterbox_amount_write,
    };

    enum class Outcome : unsigned {
        non_campaign_reset,
        campaign_letterbox_init,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t cg = memory.load32(globals_ptr_read, cinematic_globals_ptr_global);
        const std::uint32_t zero = frame.zero_ecx_and_copy_edx(cg);

        memory.store32(zero_00_write, cg + 0x00u, zero);
        memory.store32(zero_04_write, cg + 0x04u, zero);
        memory.store32(zero_08_write, cg + 0x08u, zero);
        memory.store32(zero_0c_write, cg + 0x0cu, zero);
        memory.store32(zero_10_write, cg + 0x10u, zero);
        memory.store32(zero_14_write, cg + 0x14u, zero);
        memory.store32(zero_18_write, cg + 0x18u, zero);
        memory.store32(zero_1c_write, cg + 0x1cu, zero);
        memory.store32(zero_20_write, cg + 0x20u, zero);

        const std::uint32_t neg1 = frame.set_neg1_and_titles_base(cg + offsetof(CinematicGlobalsLayout, title_ids), invalid_index);
        memory.store32(inv_08_write, cg + 0x08u, neg1);
        memory.store32(inv_0c_write, cg + 0x0cu, neg1);
        memory.store32(inv_10_write, cg + 0x10u, neg1);
        memory.store32(inv_14_write, cg + 0x14u, neg1);

        const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_ptr_global);
        frame.push_esi();
        const std::uint32_t mode = memory.load32(game_mode_read, at(opts, offsetof(GameOptionsLayout, game_mode)));
        if (frame.is_campaign_and_pop_esi(mode, game_mode_campaign)) {
            const std::uint32_t one_bits = memory.load32(unit_one_read, unit_one_global);
            memory.store8(show_letterbox_write, at(cg, offsetof(CinematicGlobalsLayout, show_letterbox)), game_mode_campaign);
            memory.store32(letterbox_amount_write, at(cg, offsetof(CinematicGlobalsLayout, letterbox_amount)), one_bits);
            frame.finish();
            return Outcome::campaign_letterbox_init;
        }

        frame.finish();
        return Outcome::non_campaign_reset;
    }
};

} // namespace halo2::native_cinematic_globals_reset_for_map
