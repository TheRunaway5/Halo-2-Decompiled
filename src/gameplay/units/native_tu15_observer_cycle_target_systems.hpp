#pragma once
// Native TU1.5 observer target cycler (247090).
// Cycles the spectated player/unit in ObserverStateLayout (ESI): determines
// team-only filtering (from multiplayer game options when [game_options+8]==2
// or via run_246e90 otherwise), selects the next player via run_246f30,
// resolves their unit datum from the players array (0x4F54F4), and updates
// target/timer fields (+0x28, +0x30, +0x34, +0x38, +0x3C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_cycle_target {

inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t game_engine_globals_global = 0x4f63b8u;
inline constexpr std::uint32_t game_engine_table_base = 0x56dfa0u;
inline constexpr std::uint32_t players_datum_array_global = 0x4f54f4u;
inline constexpr std::uint32_t sp_timer_default_global = 0x46a0e4u;
inline constexpr std::uint32_t mp_timer_default_global = 0x46a108u;

inline constexpr std::uint32_t has_teammate_target = 0x246e90u;
inline constexpr std::uint32_t next_player_target = 0x246f30u;

inline constexpr std::uint32_t game_mode_multiplayer = 2u;
inline constexpr std::uint32_t player_record_stride = 0x21cu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

struct GameOptionsLayout {
    std::byte pad_00[0x08u];
    std::uint32_t game_mode;   // +0x08
    std::byte pad_0c[0x178u];
    std::uint8_t team_flags;   // +0x184
};
static_assert(offsetof(GameOptionsLayout, game_mode) == 0x08u);
static_assert(offsetof(GameOptionsLayout, team_flags) == 0x184u);

struct ObserverStateLayout {
    std::byte pad_00[0x28u];
    float focus_timer;             // +0x28
    std::uint32_t owner_player;    // +0x2C
    std::uint32_t spectate_player; // +0x30
    std::uint32_t spectate_unit;   // +0x34
    float switch_timer;            // +0x38
    std::uint8_t settled_flag;     // +0x3C
};
static_assert(offsetof(ObserverStateLayout, focus_timer) == 0x28u);
static_assert(offsetof(ObserverStateLayout, owner_player) == 0x2cu);
static_assert(offsetof(ObserverStateLayout, spectate_player) == 0x30u);
static_assert(offsetof(ObserverStateLayout, spectate_unit) == 0x34u);
static_assert(offsetof(ObserverStateLayout, switch_timer) == 0x38u);
static_assert(offsetof(ObserverStateLayout, settled_flag) == 0x3cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct observer_cycle_target {
    enum class Access : unsigned {
        game_options_ptr_read,
        game_mode_init_read,
        engine_globals_read,
        engine_index_read,
        engine_entry_read,
        mp_team_flags_read,
        sp_owner_player_read,
        spectate_player_read,
        local_team_flag_write,
        local_team_flag_read,
        owner_player_call_read,
        spectate_player_write,
        players_array_read,
        players_data_read,
        new_player_unit_read,
        cur_spectate_unit_read,
        sp_timer_read,
        focus_timer_write,
        spectate_unit_write,
        settled_flag_write,
        game_mode_tail_read,
        mp_timer_read,
        switch_timer_write,
    };

    enum class Outcome : unsigned {
        mp_engine_active_switched,
        mp_no_engine_kept_or_none,
        sp_teammate_switched,
        sp_kept_or_none,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t obs) {
        using enum Access;

        frame.prologue_push_ecx_ebx();
        const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_ptr_global);
        const std::uint32_t mode = memory.load32(
            game_mode_init_read, at(opts, offsetof(GameOptionsLayout, game_mode)));
        const bool is_mp = frame.push_edi_and_is_mp(mode);

        bool mp_engine_active = false;
        if (is_mp) {
            const std::uint32_t eg = memory.load32(engine_globals_read, game_engine_globals_global);
            const std::uint32_t eidx = memory.load32(engine_index_read, at(eg, 0xc14u));
            const std::uint32_t entry = memory.load32(engine_entry_read, game_engine_table_base + eidx * 4u);
            if (frame.zero_al_and_test_engine(entry)) {
                mp_engine_active = true;
                const std::uint32_t tflags = memory.load8(
                    mp_team_flags_read, at(opts, offsetof(GameOptionsLayout, team_flags)));
                frame.mask_team_flag_bit0(tflags);
            }
        } else {
            const std::uint32_t owner_p = memory.load32(
                sp_owner_player_read, at(obs, offsetof(ObserverStateLayout, owner_player)));
            frame.call_has_teammate(owner_p);
        }

        const std::uint32_t cur_spec = memory.load32(
            spectate_player_read, at(obs, offsetof(ObserverStateLayout, spectate_player)));
        memory.store8(local_team_flag_write, frame.esp_off(8u), frame.al_val());
        const std::uint32_t flag_dword = memory.load32(local_team_flag_read, frame.esp_off(8u));
        const std::uint32_t owner_p = memory.load32(
            owner_player_call_read, at(obs, offsetof(ObserverStateLayout, owner_player)));
        const std::uint32_t next_p = frame.call_next_player(flag_dword, cur_spec, owner_p);
        const bool valid_p = frame.is_valid_datum(next_p);
        memory.store32(spectate_player_write, at(obs, offsetof(ObserverStateLayout, spectate_player)), next_p);

        std::uint32_t new_unit = invalid_datum;
        if (valid_p) {
            const std::uint32_t parr = memory.load32(players_array_read, players_datum_array_global);
            const std::uint32_t pdata = memory.load32(players_data_read, at(parr, 0x44u));
            const std::uint32_t poff = frame.scale_player_datum(next_p);
            new_unit = memory.load32(new_player_unit_read, at(poff + pdata, 0x2cu));
        }

        const std::uint32_t old_unit = memory.load32(
            cur_spectate_unit_read, at(obs, offsetof(ObserverStateLayout, spectate_unit)));
        const bool unit_same = frame.cmp_unit_same(new_unit, old_unit);
        (void)memory.load32(sp_timer_read, sp_timer_default_global);

        bool switched = false;
        if (!unit_same && frame.is_valid_datum(new_unit)) {
            switched = true;
            memory.store32(focus_timer_write, at(obs, offsetof(ObserverStateLayout, focus_timer)), frame.xmm0_bits());
            memory.store32(spectate_unit_write, at(obs, offsetof(ObserverStateLayout, spectate_unit)), new_unit);
            memory.store8(settled_flag_write, at(obs, offsetof(ObserverStateLayout, settled_flag)), 0u);
        }

        const std::uint32_t tail_mode = memory.load32(
            game_mode_tail_read, at(opts, offsetof(GameOptionsLayout, game_mode)));
        if (frame.cmp_mp_and_pop_edi_ebx(tail_mode)) {
            (void)memory.load32(mp_timer_read, mp_timer_default_global);
        }
        memory.store32(switch_timer_write, at(obs, offsetof(ObserverStateLayout, switch_timer)), frame.xmm0_bits());
        frame.finish();

        if (is_mp) {
            return (mp_engine_active && switched) ? Outcome::mp_engine_active_switched : Outcome::mp_no_engine_kept_or_none;
        }
        return switched ? Outcome::sp_teammate_switched : Outcome::sp_kept_or_none;
    }
};

} // namespace halo2::native_observer_cycle_target
