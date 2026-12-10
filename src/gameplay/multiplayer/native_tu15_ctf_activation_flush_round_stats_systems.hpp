#pragma once
// Pure native logic for CTF round-to-game stats table flush (0x001F1A60).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_flush_round_stats {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kGameGlobalsAddr = 0x4f3218u;
inline constexpr std::uint32_t kSimStateAddr = 0x4dc04cu;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint32_t kPlayerRowCount = 16u;
inline constexpr std::uint32_t kTeamRowCount = 8u;
inline constexpr std::uint32_t kPlayerRowStride = 0x1cu;
inline constexpr std::uint32_t kTeamRowStride = 0x12u;
inline constexpr std::uint32_t kTeamRowsOffset = 0x1c4u;

struct PlayerStatRow {
    std::uint32_t header_word;
    std::uint16_t round_score;
    std::uint16_t total_score;
    std::uint8_t pad8[0xe];
    std::uint16_t round_aux_a;
    std::uint16_t round_aux_b;
    std::uint32_t round_tail;
};
static_assert(offsetof(PlayerStatRow, round_score) == 0x4u);
static_assert(offsetof(PlayerStatRow, total_score) == 0x6u);
static_assert(offsetof(PlayerStatRow, round_aux_a) == 0x16u);
static_assert(offsetof(PlayerStatRow, round_aux_b) == 0x18u);
static_assert(offsetof(PlayerStatRow, round_tail) == 0x1cu);

struct TeamStatRow {
    std::uint16_t round_score;
    std::uint16_t total_score;
    std::uint8_t pad4[0xe];
};
static_assert(offsetof(TeamStatRow, round_score) == 0x0u);
static_assert(offsetof(TeamStatRow, total_score) == 0x2u);
static_assert(sizeof(TeamStatRow) == 0x12u);

namespace ctf_activation_flush_round_stats {

enum class Access : unsigned {
    globals_r,
    arg_table_r0,
    p_round_score_r,
    p_aux_a_w,
    p_tail_w,
    p_aux_b_w,
    p_total_score_r,
    p_total_score_w,
    p_game_globals_r,
    p_keep_round_r,
    p_round_zero_w,
    p_etype_r,
    p_engine_r,
    p_global_sim_r,
    p_sim_state_r,
    p_sim_role_r,
    p_sim_world_r,
    p_sim_entities_r,
    p_sim_eflags_r,
    p_sim_dirty_r,
    p_sim_dirty_w,
    arg_table_r1,
    t_round_score_r,
    t_total_score_r,
    t_total_score_w,
    t_game_globals_r,
    t_keep_round_r,
    t_round_zero_w,
    t_etype_r,
    t_engine_r,
    t_global_sim_r,
    t_sim_state_r,
    t_sim_role_r,
    t_sim_world_r,
    t_sim_entities_r,
    t_sim_eflags_r,
    t_sim_dirty_r,
    t_sim_dirty_w,
};

enum class Outcome : unsigned {
    flushed_clean,
    flushed_with_sim_dirty,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    bool any_dirty = false;
    control.push_ebx();
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    control.push_ebp_esi();
    const std::uint32_t table0 = memory.load32(Access::arg_table_r0, control.esp() + 0x10u);
    std::uint32_t p_cursor = control.init_player_loop(table0);
    std::uint32_t p_idx = 0u;
    while (true) {
        const std::uint16_t rscore = std::uint16_t(memory.load16(Access::p_round_score_r, p_cursor - 0x18u));
        const bool nonzero = control.cmp_round_nonzero_p(rscore);
        memory.store16(Access::p_aux_a_w, p_cursor - 6u, 0u);
        memory.store32(Access::p_tail_w, p_cursor, 0u);
        memory.store16(Access::p_aux_b_w, p_cursor - 4u, 0u);
        if (nonzero) {
            const std::uint16_t cur_tot = std::uint16_t(memory.load16(Access::p_total_score_r, p_cursor - 0x16u));
            memory.store16(Access::p_total_score_w, p_cursor - 0x16u, control.add_u16(cur_tot, rscore));
            const std::uint32_t gg = memory.load32(Access::p_game_globals_r, kGameGlobalsAddr);
            const std::uint8_t keep = std::uint8_t(memory.load8(Access::p_keep_round_r, gg + 0x1128u));
            if (!control.test_byte_nonzero(keep)) {
                memory.store16(Access::p_round_zero_w, p_cursor - 0x18u, 0u);
            }
            const std::uint32_t etype = memory.load32(Access::p_etype_r, eg + 0xc14u);
            const std::uint32_t engine = memory.load32(Access::p_engine_r, kGameEngineVtableTable + etype * 4u);
            const std::uint32_t bit = control.shift_one_edi_and_test_engine(p_idx, engine);
            if (bit != 0u) {
                const std::uint32_t gsim = memory.load32(Access::p_global_sim_r, eg + 0x28u);
                if (!control.is_invalid(gsim)) {
                    const std::uint32_t ss = memory.load32(Access::p_sim_state_r, kSimStateAddr);
                    const std::uint32_t role = memory.load32(Access::p_sim_role_r, ss + 8u);
                    if (control.is_sim_authority(role)) {
                        const std::uint32_t sw = memory.load32(Access::p_sim_world_r, ss + 4u);
                        const std::uint32_t ents = memory.load32(Access::p_sim_entities_r, sw + 0x20a4u);
                        const std::uint32_t sim_tbl = control.add_eax_2098(sw);
                        const std::uint32_t eidx = control.mask_sim_edx(gsim);
                        const std::uint8_t ef = std::uint8_t(memory.load8(Access::p_sim_eflags_r, ents + eidx * 8u + 0x44u));
                        if (control.test_bit4(ef)) {
                            const std::uint32_t entry = control.compute_dirty_entry_p(sim_tbl, eidx);
                            const std::uint32_t cur_m = memory.load32(Access::p_sim_dirty_r, entry + 0xcu);
                            memory.store32(Access::p_sim_dirty_w, entry + 0xcu, control.or_mask(cur_m, bit));
                            any_dirty = true;
                        }
                    }
                    control.zero_ebp();
                }
            }
        }
        if (!control.step_player_loop(p_idx, p_cursor)) break;
    }
    const std::uint32_t table1 = memory.load32(Access::arg_table_r1, control.esp() + 0x14u);
    std::uint32_t t_cursor = control.init_team_loop(table1);
    std::uint32_t t_idx = 0u;
    while (true) {
        const std::uint16_t rscore = std::uint16_t(memory.load16(Access::t_round_score_r, t_cursor));
        if (control.test_u16_nonzero(rscore)) {
            const std::uint16_t cur_tot = std::uint16_t(memory.load16(Access::t_total_score_r, t_cursor + 2u));
            memory.store16(Access::t_total_score_w, t_cursor + 2u, control.add_u16(cur_tot, rscore));
            const std::uint32_t gg = memory.load32(Access::t_game_globals_r, kGameGlobalsAddr);
            const std::uint8_t keep = std::uint8_t(memory.load8(Access::t_keep_round_r, gg + 0x1128u));
            if (!control.test_byte_nonzero(keep)) {
                memory.store16(Access::t_round_zero_w, t_cursor, 0u);
            }
            const std::uint32_t bit = control.shift_team_bit(t_idx);
            const std::uint32_t etype = memory.load32(Access::t_etype_r, eg + 0xc14u);
            const std::uint32_t engine = memory.load32(Access::t_engine_r, kGameEngineVtableTable + etype * 4u);
            if (control.test_nonnull(engine)) {
                const std::uint32_t gsim = memory.load32(Access::t_global_sim_r, eg + 0x28u);
                if (!control.is_invalid(gsim)) {
                    const std::uint32_t ss = memory.load32(Access::t_sim_state_r, kSimStateAddr);
                    const std::uint32_t role = memory.load32(Access::t_sim_role_r, ss + 8u);
                    if (control.is_sim_authority(role)) {
                        const std::uint32_t sw = memory.load32(Access::t_sim_world_r, ss + 4u);
                        const std::uint32_t ents = memory.load32(Access::t_sim_entities_r, sw + 0x20a4u);
                        const std::uint32_t sim_tbl = control.add_eax_2098(sw);
                        const std::uint32_t eidx = control.mask_sim_ecx(gsim);
                        const std::uint8_t ef = std::uint8_t(memory.load8(Access::t_sim_eflags_r, ents + eidx * 8u + 0x44u));
                        if (control.test_bit4(ef)) {
                            const std::uint32_t entry = control.compute_dirty_entry_t(sim_tbl, eidx);
                            const std::uint32_t cur_m = memory.load32(Access::t_sim_dirty_r, entry + 0xcu);
                            memory.store32(Access::t_sim_dirty_w, entry + 0xcu, control.or_mask(cur_m, bit));
                            any_dirty = true;
                        }
                    }
                }
            }
        }
        if (!control.step_team_loop(t_idx, t_cursor)) break;
    }
    control.finish();
    return any_dirty ? Outcome::flushed_with_sim_dirty : Outcome::flushed_clean;
}

} // namespace ctf_activation_flush_round_stats
} // namespace halo2::native_ctf_activation_flush_round_stats
