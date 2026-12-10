#pragma once
// Pure native logic for CTF per-player objective state reset (0x00160680).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_reset_player_objectives {

inline constexpr std::uint32_t kPlayersDataArrayAddr = 0x4f54f4u;
inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kSimStateAddr = 0x4dc04cu;
inline constexpr std::uint32_t kDataIteratorNextTarget = 0x1a8e50u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct PlayerObjectiveState {
    std::uint8_t pad0[0x164];
    std::uint32_t objective_timer;
};
static_assert(offsetof(PlayerObjectiveState, objective_timer) == 0x164u);

struct EnginePlayerObjectiveSlot {
    std::uint8_t pad0[0x2c];
    std::uint32_t player_sim_entities[16];
    std::uint8_t pad1[0x4ec];
    std::uint8_t player_objective_flags[16 * 24];
};
static_assert(offsetof(EnginePlayerObjectiveSlot, player_sim_entities) == 0x2cu);
static_assert(offsetof(EnginePlayerObjectiveSlot, player_objective_flags) == 0x558u);

namespace ctf_activation_reset_player_objectives {

enum class Access : unsigned {
    players_array_r,
    iter_array_w,
    iter_next_w,
    iter_datum_w,
    engine_globals_r,
    iter_datum_r,
    iter_current_r,
    player_timer_w,
    engine_player_flag_w,
    etype_r,
    engine_ptr_r,
    player_sim_datum_r,
    sim_state_r,
    sim_role_r,
    sim_world_r,
    sim_entities_r,
    sim_entity_flags_r,
    sim_dirty_r,
    sim_dirty_w,
};

enum class Outcome : unsigned {
    empty_players,
    reset_players,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.alloc_frame();
    const std::uint32_t players = memory.load32(Access::players_array_r, kPlayersDataArrayAddr);
    memory.store32(Access::iter_array_w, control.esp() + 4u, players);
    const std::uint32_t iter = control.init_iter();
    memory.store32(Access::iter_next_w, iter + 0xcu, kInvalidDatum);
    memory.store32(Access::iter_datum_w, iter + 8u, kInvalidDatum);
    if (!control.advance_initial()) {
        control.finish_empty();
        return Outcome::empty_players;
    }
    control.push_edi();
    const std::uint32_t eg = memory.load32(Access::engine_globals_r, kGameEngineGlobalsAddr);
    for (;;) {
        const std::uint32_t datum = memory.load32(Access::iter_datum_r, control.esp() + 0x10u);
        const std::uint32_t player = memory.load32(Access::iter_current_r, control.esp() + 8u);
        const std::uint32_t idx = control.mask_u16_eax(datum);
        memory.store32(Access::player_timer_w, player + std::uint32_t(offsetof(PlayerObjectiveState, objective_timer)), 0u);
        const std::uint32_t off8 = control.compute_flag_slot_index(idx);
        memory.store8(Access::engine_player_flag_w, eg + off8 * 8u, 0u);
        const std::uint32_t etype = memory.load32(Access::etype_r, eg + 0xc14u);
        const std::uint32_t engine = memory.load32(Access::engine_ptr_r, kGameEngineVtableTable + etype * 4u);
        if (control.test_nonnull(engine)) {
            const std::uint32_t sidx = control.sext_ax_to_edx(idx);
            const std::uint32_t sim_datum = memory.load32(Access::player_sim_datum_r, eg + 0x2cu + sidx * 4u);
            if (!control.is_invalid(sim_datum)) {
                const std::uint32_t ss = memory.load32(Access::sim_state_r, kSimStateAddr);
                const std::uint32_t role = memory.load32(Access::sim_role_r, ss + 8u);
                if (control.is_sim_authority(role)) {
                    const std::uint32_t sw = memory.load32(Access::sim_world_r, ss + 4u);
                    const std::uint32_t ents = memory.load32(Access::sim_entities_r, sw + 0x20a4u);
                    const std::uint32_t sim_tbl = control.add_eax_2098(sw);
                    const std::uint32_t eidx = control.mask_sim_ecx(sim_datum);
                    const std::uint8_t eflags = std::uint8_t(memory.load8(Access::sim_entity_flags_r, ents + eidx * 8u + 0x44u));
                    if (control.test_bit4(eflags)) {
                        const std::uint32_t entry = control.compute_dirty_entry(sim_tbl, eidx);
                        const std::uint32_t cur = memory.load32(Access::sim_dirty_r, entry + 0xcu);
                        memory.store32(Access::sim_dirty_w, entry + 0xcu, control.or_dirty_bit1(cur));
                    }
                }
            }
        }
        if (!control.advance_loop()) break;
    }
    control.finish_pop_edi();
    return Outcome::reset_players;
}

} // namespace ctf_activation_reset_player_objectives
} // namespace halo2::native_ctf_activation_reset_player_objectives
