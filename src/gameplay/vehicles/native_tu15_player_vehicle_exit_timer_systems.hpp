#pragma once
// Pure game logic for player vehicle exit cooldown and multiplayer notification, 154C70.
// Outside simulation mode 4, sets bit 3 on player+0x3, stores rounded tick_rate
// scaled by [0x46A11C] into player+0x180, and if an active MP engine handler
// exists at [0x56DFA0 + engine*4] with a valid slot handle, invokes 0xB7E50.
#include <cstddef>
#include <cstdint>

namespace halo2::native_player_vehicle_exit_timer {

inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t players_table_ptr_global = 0x4f54f4u;
inline constexpr std::uint32_t game_time_ptr_global = 0x51df54u;
inline constexpr std::uint32_t exit_timer_scale_global = 0x46a11cu;
inline constexpr std::uint32_t mp_globals_ptr_global = 0x4f63b8u;
inline constexpr std::uint32_t mp_engine_table_base = 0x56dfa0u;
inline constexpr std::uint32_t mp_notify_target = 0xb7e50u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t stack_frame_bytes = 8u;
inline constexpr std::uint8_t skipped_sim_mode = 4u;
inline constexpr std::uint8_t player_exit_flag_mask = 0x8u;
inline constexpr std::uint32_t mp_notify_flag = 0x100u;

struct GameOptions {
    std::uint8_t reserved_00[0xc];
    std::uint8_t simulation_mode;
};
static_assert(offsetof(GameOptions, simulation_mode) == 0xcu);

struct PlayersTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(PlayersTable, entries_ptr) == 0x44u);

struct GameTimeGlobals {
    std::uint16_t reserved_00;
    std::int16_t tick_rate;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x2u);

struct PlayerRecord {
    std::uint8_t reserved_00[0x3];
    std::uint8_t flags_03;
    std::uint8_t reserved_04[0x17c];
    std::uint16_t vehicle_exit_timer;
};
static_assert(offsetof(PlayerRecord, flags_03) == 0x3u);
static_assert(offsetof(PlayerRecord, vehicle_exit_timer) == 0x180u);

struct MpGlobals {
    std::uint8_t reserved_00[0x2c];
    std::uint32_t slot_handles[16];
    std::uint8_t reserved_6c[0xba8];
    std::uint32_t engine_index;
};
static_assert(offsetof(MpGlobals, slot_handles) == 0x2cu);
static_assert(offsetof(MpGlobals, engine_index) == 0xc14u);

namespace player_vehicle_exit_timer {

enum class Access : unsigned {
    game_options_ptr_read,
    sim_mode_read,
    players_table_ptr_read,
    players_data_ptr_read,
    game_time_ptr_read,
    player_flags_read,
    player_flags_write,
    tick_rate_read,
    timer_scale_read,
    local_float_spill_write,
    local_float_spill_read,
    local_int_spill_write,
    local_int_spill_read,
    player_timer_write,
    mp_globals_ptr_read,
    mp_engine_index_read,
    mp_engine_handler_read,
    mp_slot_handle_read,
};

enum class Outcome : unsigned {
    skipped_mode_four,
    no_mp_handler,
    no_slot_handle,
    notified_mp_handler,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_ptr_global);
    const std::uint8_t sim_mode = memory.load8(sim_mode_read, opts + offsetof(GameOptions, simulation_mode));
    if (frame.alloc_and_is_mode_four(sim_mode)) {
        frame.finish();
        return Outcome::skipped_mode_four;
    }

    const std::uint32_t players_table = memory.load32(players_table_ptr_read, players_table_ptr_global);
    const std::uint32_t player_off = frame.compute_player_offset();
    frame.push_esi();
    const std::uint32_t players_base = memory.load32(
        players_data_ptr_read, players_table + offsetof(PlayersTable, entries_ptr));
    const std::uint32_t time_ptr = memory.load32(game_time_ptr_read, game_time_ptr_global);

    const std::uint32_t flag_addr = players_base + player_off + offsetof(PlayerRecord, flags_03);
    const std::uint8_t cur_flags = memory.load8(player_flags_read, flag_addr);
    const std::uint8_t next_flags = frame.or_exit_flag(cur_flags);
    memory.store8(player_flags_write, flag_addr, next_flags);

    const std::uint16_t raw_tick_rate = memory.load16(
        tick_rate_read, time_ptr + offsetof(GameTimeGlobals, tick_rate));
    const std::uint32_t player_ptr = frame.add_player_base_and_cvtsi(player_off, players_base, raw_tick_rate);
    const std::uint32_t scale_bits = memory.load32(timer_scale_read, exit_timer_scale_global);
    const std::uint32_t scaled_bits = frame.mul_tick_rate(scale_bits);

    memory.store32(local_float_spill_write, frame.esp_off(4u), scaled_bits);
    const std::uint32_t spilled_f = memory.load32(local_float_spill_read, frame.esp_off(4u));
    const std::uint32_t spilled_i = frame.x87_round_to_int(spilled_f);
    memory.store32(local_int_spill_write, frame.esp_off(8u), spilled_i);
    const std::uint16_t timer16 = memory.load16(local_int_spill_read, frame.esp_off(8u));
    memory.store16(player_timer_write, player_ptr + offsetof(PlayerRecord, vehicle_exit_timer), timer16);

    const std::uint32_t mp_globals = memory.load32(mp_globals_ptr_read, mp_globals_ptr_global);
    const std::uint32_t engine_idx = memory.load32(
        mp_engine_index_read, mp_globals + offsetof(MpGlobals, engine_index));
    const std::uint32_t handler = memory.load32(
        mp_engine_handler_read, mp_engine_table_base + engine_idx * 4u);
    const bool has_handler = frame.test_handler_and_pop_esi(handler);
    if (!has_handler) {
        frame.finish();
        return Outcome::no_mp_handler;
    }

    const std::uint32_t slot_idx = frame.sext_player_slot_index();
    const std::uint32_t slot_handle = memory.load32(
        mp_slot_handle_read, mp_globals + offsetof(MpGlobals, slot_handles) + slot_idx * 4u);
    if (frame.is_invalid_handle(slot_handle)) {
        frame.finish();
        return Outcome::no_slot_handle;
    }

    frame.call_mp_notify(slot_handle, mp_notify_target);
    frame.finish();
    return Outcome::notified_mp_handler;
}

} // namespace player_vehicle_exit_timer
} // namespace halo2::native_player_vehicle_exit_timer
