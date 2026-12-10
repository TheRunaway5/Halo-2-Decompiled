#pragma once
// Pure native logic for CTF round state reset orchestrator (0x0015A560).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_reset_round_state {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kGameGlobalsAddr = 0x4f3218u;
inline constexpr std::uint32_t kRoundActiveFlagAddr = 0x51dfa0u;
inline constexpr std::uint32_t kRoundSecondaryFlagAddr = 0x51dfa1u;
inline constexpr std::uint32_t kClearSlotCount = 0x1bu;
inline constexpr std::uint32_t kEngineRoundResetBit = 0x20u;
inline constexpr std::uint32_t kNotifyRoundChangeTarget = 0x15c840u;
inline constexpr std::uint32_t kResetPlayerObjectivesTarget = 0x160680u;
inline constexpr std::uint32_t kClearObjectiveMarkersTarget = 0x15d750u;
inline constexpr std::uint32_t kFlushRoundStatsTarget = 0x1f1a60u;
inline constexpr std::uint32_t kResetPlayerRoundFlagsTarget = 0x15a500u;

struct GameEngineRoundState {
    std::uint32_t flags;
    std::uint8_t pad0[0x6a];
    std::int16_t current_round;
    std::uint8_t pad1[0x4];
    std::uint32_t round_clear_block[0x1b];
    std::uint16_t round_timer;
    std::uint8_t pad2[0x222];
    std::uint8_t stats_table_start;
    std::uint8_t pad3[0x4d7];
    std::uint8_t objective_markers_start;
    std::uint8_t pad4[0x437];
    std::uint32_t engine_type;
};
static_assert(offsetof(GameEngineRoundState, flags) == 0x0u);
static_assert(offsetof(GameEngineRoundState, current_round) == 0x6eu);
static_assert(offsetof(GameEngineRoundState, round_clear_block) == 0x74u);
static_assert(offsetof(GameEngineRoundState, round_timer) == 0xe0u);
static_assert(offsetof(GameEngineRoundState, stats_table_start) == 0x304u);
static_assert(offsetof(GameEngineRoundState, objective_markers_start) == 0x7dcu);
static_assert(offsetof(GameEngineRoundState, engine_type) == 0xc14u);

struct GameGlobalsHeader {
    std::uint8_t pad0[0xc];
    std::uint8_t campaign_or_mode;
    std::uint8_t pad1[0x183];
    std::uint16_t default_round_timer;
};
static_assert(offsetof(GameGlobalsHeader, campaign_or_mode) == 0xcu);
static_assert(offsetof(GameGlobalsHeader, default_round_timer) == 0x190u);

namespace ctf_activation_reset_round_state {

enum class Access : unsigned {
    globals_r0,
    etype_r0,
    engine_r0,
    clear_block_w,
    current_round_r,
    game_globals_r0,
    default_timer_r,
    round_timer_w,
    globals_r1,
    game_globals_r1,
    mode_r1,
    globals_r2,
    etype_r2,
    engine_r2,
    flags_r,
    flags_w,
    game_globals_r2,
    mode_r2,
    active_flag_r,
    secondary_flag_w,
    etype_r3,
    engine_r3,
    vtable_r,
    tail_target_r,
};

enum class Outcome : unsigned {
    no_active_engine,
    mode4_tail,
    full_reset_tail,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_esi();
    std::uint32_t globals = memory.load32(Access::globals_r0, kGameEngineGlobalsAddr);
    const std::uint32_t etype0 = memory.load32(
        Access::etype_r0, globals + std::uint32_t(offsetof(GameEngineRoundState, engine_type)));
    const std::uint32_t engine0 = memory.load32(Access::engine_r0, kGameEngineVtableTable + etype0 * 4u);
    if (!control.test_nonnull(engine0)) {
        control.finish_early();
        return Outcome::no_active_engine;
    }
    control.prepare_clear_block(globals + std::uint32_t(offsetof(GameEngineRoundState, round_clear_block)));
    const std::uint32_t delta = control.direction_delta();
    std::uint32_t cursor = globals + std::uint32_t(offsetof(GameEngineRoundState, round_clear_block));
    for (std::uint32_t rem = kClearSlotCount; rem != 0u; --rem) {
        memory.store32(Access::clear_block_w, cursor, 0u);
        cursor += delta;
        control.step_clear(cursor, rem - 1u);
    }
    const std::uint16_t cur_round = std::uint16_t(memory.load16(
        Access::current_round_r, globals + std::uint32_t(offsetof(GameEngineRoundState, current_round))));
    control.compare_round_zero(cur_round);
    const std::uint32_t game_globals0 = memory.load32(Access::game_globals_r0, kGameGlobalsAddr);
    const std::uint16_t def_timer = std::uint16_t(memory.load16(
        Access::default_timer_r, game_globals0 + std::uint32_t(offsetof(GameGlobalsHeader, default_round_timer))));
    memory.store16(Access::round_timer_w, globals + std::uint32_t(offsetof(GameEngineRoundState, round_timer)), def_timer);
    if (control.round_gt_zero()) {
        control.call_notify_round_change();
        globals = memory.load32(Access::globals_r1, kGameEngineGlobalsAddr);
    }
    const std::uint32_t game_globals1 = memory.load32(Access::game_globals_r1, kGameGlobalsAddr);
    const std::uint8_t mode1 = std::uint8_t(memory.load8(
        Access::mode_r1, game_globals1 + std::uint32_t(offsetof(GameGlobalsHeader, campaign_or_mode))));
    const bool is_mode4 = control.is_mode_four(mode1);
    if (!is_mode4) {
        control.call_reset_player_objectives();
        control.call_clear_objective_markers(globals + std::uint32_t(offsetof(GameEngineRoundState, objective_markers_start)));
        globals = memory.load32(Access::globals_r2, kGameEngineGlobalsAddr);
        const std::uint32_t etype2 = memory.load32(
            Access::etype_r2, globals + std::uint32_t(offsetof(GameEngineRoundState, engine_type)));
        const std::uint32_t engine2 = memory.load32(Access::engine_r2, kGameEngineVtableTable + etype2 * 4u);
        if (control.test_nonnull(engine2)) {
            const std::uint32_t stats_ptr = control.compute_stats_ptr(
                globals + std::uint32_t(offsetof(GameEngineRoundState, stats_table_start)));
            if (control.test_nonnull(stats_ptr)) {
                control.call_flush_round_stats(stats_ptr);
            }
        }
        const std::uint32_t cur_flags = memory.load32(Access::flags_r, globals);
        memory.store32(Access::flags_w, globals, control.or_flag20(cur_flags));
    }
    const std::uint32_t game_globals2 = memory.load32(Access::game_globals_r2, kGameGlobalsAddr);
    const std::uint8_t mode2 = std::uint8_t(memory.load8(
        Access::mode_r2, game_globals2 + std::uint32_t(offsetof(GameGlobalsHeader, campaign_or_mode))));
    const bool is_mode4_post = control.is_mode_four_and_pop_edi(mode2);
    if (!is_mode4_post) {
        const std::uint8_t active = std::uint8_t(memory.load8(Access::active_flag_r, kRoundActiveFlagAddr));
        if (control.test_byte_nonzero(active)) {
            memory.store8(Access::secondary_flag_w, kRoundSecondaryFlagAddr, 0u);
        }
    }
    control.call_reset_player_round_flags();
    const std::uint32_t etype3 = memory.load32(
        Access::etype_r3, globals + std::uint32_t(offsetof(GameEngineRoundState, engine_type)));
    const std::uint32_t engine3 = memory.load32(Access::engine_r3, kGameEngineVtableTable + etype3 * 4u);
    const std::uint32_t vtable = memory.load32(Access::vtable_r, engine3);
    control.pop_esi();
    const std::uint32_t tail_fn = memory.load32(Access::tail_target_r, vtable + 0xcu);
    control.tail_dispatch(tail_fn);
    return is_mode4 ? Outcome::mode4_tail : Outcome::full_reset_tail;
}

} // namespace ctf_activation_reset_round_state
} // namespace halo2::native_ctf_activation_reset_round_state
