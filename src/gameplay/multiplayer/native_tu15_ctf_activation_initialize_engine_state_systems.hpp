#pragma once
// Pure native logic for CTF game-engine state initialization (0x0015AFB0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_initialize_engine_state {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kGameGlobalsAddr = 0x4f3218u;
inline constexpr std::uint32_t kLocalPlayersAddr = 0x4f54f0u;
inline constexpr std::uint32_t kSimStateAddr = 0x4dc04cu;
inline constexpr std::uint32_t kInitialWeightConstAddr = 0x46a0d0u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint32_t kResetRoundStateTarget = 0x15a560u;
inline constexpr std::uint32_t kHandleEngineEventTarget = 0x15f5e0u;
inline constexpr std::uint32_t kUpdatePlayerCountFlagsTarget = 0x15b840u;
inline constexpr std::uint32_t kCreateSoundTarget = 0xb7d60u;
inline constexpr std::uint32_t kAllocSimEntityTarget = 0x8df30u;
inline constexpr std::uint32_t kCommitSimEntityTarget = 0x8e220u;

struct LocalPlayersHeader {
    std::uint8_t pad0[0xc];
    std::uint32_t slot_datums[4];
};
static_assert(offsetof(LocalPlayersHeader, slot_datums) == 0xcu);

struct EngineInitGlobals {
    std::uint8_t pad0[0x24];
    std::uint32_t objective_sound_datum;
    std::uint32_t global_sim_entity;
    std::uint32_t player_sim_entities[16];
    std::uint16_t engine_initialized_word;
    std::uint8_t pad1[0x76];
    std::uint32_t local_player_weights[4];
    std::uint8_t local_player_mask;
    std::uint8_t pad2[0xb0f];
    std::uint32_t engine_initialized_dword;
    std::uint8_t pad3[0xc];
    std::uint32_t engine_type;
};
static_assert(offsetof(EngineInitGlobals, objective_sound_datum) == 0x24u);
static_assert(offsetof(EngineInitGlobals, global_sim_entity) == 0x28u);
static_assert(offsetof(EngineInitGlobals, player_sim_entities) == 0x2cu);
static_assert(offsetof(EngineInitGlobals, engine_initialized_word) == 0x6cu);
static_assert(offsetof(EngineInitGlobals, local_player_weights) == 0xe4u);
static_assert(offsetof(EngineInitGlobals, local_player_mask) == 0xf4u);
static_assert(offsetof(EngineInitGlobals, engine_initialized_dword) == 0xc04u);
static_assert(offsetof(EngineInitGlobals, engine_type) == 0xc14u);

namespace ctf_activation_initialize_engine_state {

enum class Access : unsigned {
    globals_r0,
    etype_r0,
    engine_r0,
    game_globals_r0,
    mode_r0,
    local_players_r,
    slot_init_r,
    weight_const_r,
    globals_loop_w_r,
    globals_loop_m_r,
    weight_w,
    mask_r,
    mask_w,
    slot_next_r,
    globals_mark_r,
    init_word_w,
    init_dword_w,
    game_globals_r1,
    mode_r1,
    globals_snd_r,
    etype_snd_r,
    engine_snd_r,
    vtable_snd_r,
    vtbl_snd_fn_r,
    sim_state_snd_r,
    sim_world_snd_r,
    globals_snd_w_r,
    snd_datum_w,
    sim_state_g_r,
    sim_role_g_r,
    sim_world_g_r,
    sim_ent_g_w,
    sim_state_g2_r,
    sim_world_g2_r,
    globals_g_r,
    global_sim_w,
    sim_state_p_r,
    sim_role_p_r,
    sim_world_p_r,
    sim_ent_p_w,
    sim_world_p2_r,
    globals_p_r,
    player_sim_w,
    globals_end_r,
    etype_end_r,
    engine_end_r,
    vtable_end_r,
    vtbl_end_fn_r,
};

enum class Outcome : unsigned {
    no_active_engine,
    initialized_tail,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t g0 = memory.load32(Access::globals_r0, kGameEngineGlobalsAddr);
    const std::uint32_t et0 = memory.load32(
        Access::etype_r0, g0 + std::uint32_t(offsetof(EngineInitGlobals, engine_type)));
    const std::uint32_t eng0 = memory.load32(Access::engine_r0, kGameEngineVtableTable + et0 * 4u);
    if (!control.test_nonnull(eng0)) {
        control.finish_early();
        return Outcome::no_active_engine;
    }
    const std::uint32_t gg0 = memory.load32(Access::game_globals_r0, kGameGlobalsAddr);
    const std::uint8_t mode0 = std::uint8_t(memory.load8(Access::mode_r0, gg0 + 0xcu));
    if (!control.is_mode_four(mode0)) {
        control.call_reset_round_state();
    }
    control.push_callee_saved();
    const std::uint32_t local_players = memory.load32(Access::local_players_r, kLocalPlayersAddr);
    std::uint32_t slot = control.init_local_scan(local_players + 0xcu);
    {
        std::uint32_t idx = 0u;
        std::uint32_t ptr = local_players + 0xcu;
        while (true) {
            const std::uint32_t datum = memory.load32(Access::slot_init_r, ptr);
            if (!control.is_invalid(datum)) {
                slot = control.select_initial_slot(idx);
                break;
            }
            idx = control.inc_eax(idx);
            ptr = control.add_edx4(ptr);
            if (!control.lt_four(idx)) break;
        }
    }
    const bool has_local = control.check_slot_and_set_one(slot);
    if (has_local) {
        const std::uint32_t weight_bits = memory.load32(Access::weight_const_r, kInitialWeightConstAddr);
        control.load_weight_xmm0(weight_bits);
        while (true) {
            const std::uint32_t gw = memory.load32(Access::globals_loop_w_r, kGameEngineGlobalsAddr);
            const std::uint32_t gm = memory.load32(Access::globals_loop_m_r, kGameEngineGlobalsAddr);
            memory.store32(Access::weight_w, gw + 0xe4u + slot * 4u, control.weight_xmm0_bits());
            const std::uint8_t bit = control.shift_one_byte(slot);
            const std::uint8_t cur_mask = std::uint8_t(memory.load8(Access::mask_r, gm + 0xf4u));
            memory.store8(Access::mask_w, gm + 0xf4u, control.or_mask_byte(cur_mask, bit));
            std::uint32_t next_slot = control.advance_local_slot(slot);
            std::uint32_t found = kInvalidDatum;
            if (control.lt_four(next_slot)) {
                std::uint32_t ptr = control.set_edx_slot_ptr(local_players + 0xcu + next_slot * 4u);
                while (true) {
                    const std::uint32_t d = memory.load32(Access::slot_next_r, ptr);
                    if (!control.is_invalid(d)) {
                        found = control.select_next_slot(next_slot);
                        break;
                    }
                    next_slot = control.inc_ecx(next_slot);
                    ptr = control.add_edx4(ptr);
                    if (!control.lt_four(next_slot)) break;
                }
            }
            if (!control.commit_next_slot(found)) break;
            slot = found;
        }
    }
    const std::uint32_t gm_mark = memory.load32(Access::globals_mark_r, kGameEngineGlobalsAddr);
    memory.store16(Access::init_word_w, gm_mark + 0x6cu, 1u);
    memory.store32(Access::init_dword_w, gm_mark + 0xc04u, 1u);
    const std::uint32_t gg1 = memory.load32(Access::game_globals_r1, kGameGlobalsAddr);
    const std::uint8_t mode1 = std::uint8_t(memory.load8(Access::mode_r1, gg1 + 0xcu));
    if (control.is_mode_four(mode1)) {
        control.call_handle_engine_event();
    }
    const std::uint32_t gs = memory.load32(Access::globals_snd_r, kGameEngineGlobalsAddr);
    const std::uint32_t ets = memory.load32(Access::etype_snd_r, gs + 0xc14u);
    const std::uint32_t engs = memory.load32(Access::engine_snd_r, kGameEngineVtableTable + ets * 4u);
    if (control.test_nonnull(engs)) {
        const std::uint32_t vt = memory.load32(Access::vtable_snd_r, engs);
        const std::uint32_t fn = memory.load32(Access::vtbl_snd_fn_r, vt + 0x9cu);
        const std::uint32_t tag_datum = control.call_vtable_sound_tag(fn);
        if (!control.is_invalid(tag_datum)) {
            const std::uint32_t snd_datum = control.call_create_sound(tag_datum);
            if (!control.is_invalid(snd_datum)) {
                const std::uint32_t ss = memory.load32(Access::sim_state_snd_r, kSimStateAddr);
                const std::uint32_t sw = memory.load32(Access::sim_world_snd_r, ss + 4u);
                const std::uint32_t gsw = memory.load32(Access::globals_snd_w_r, kGameEngineGlobalsAddr);
                control.add_ecx_2098(sw);
                memory.store32(Access::snd_datum_w, gsw + 0x24u, snd_datum);
                control.call_commit_sim_entity(0x15b0d3u, 0x15b0d8u);
            }
        }
    }
    {
        const std::uint32_t ss = memory.load32(Access::sim_state_g_r, kSimStateAddr);
        const std::uint32_t role = memory.load32(Access::sim_role_g_r, ss + 8u);
        if (control.is_sim_authority(role)) {
            const std::uint32_t sw = memory.load32(Access::sim_world_g_r, ss + 4u);
            const std::uint32_t sim_tbl = control.prep_alloc_sim(sw, 7u, 0x15b0f8u, 0x15b100u);
            const std::uint32_t sim_id = control.call_alloc_sim(0x15b101u, 0x15b106u);
            if (!control.is_invalid(sim_id)) {
                const std::uint32_t idx9 = control.scale_sim_index(sim_id);
                memory.store32(Access::sim_ent_g_w, sim_tbl + idx9 * 4u + 0x1cu, kInvalidDatum);
                const std::uint32_t ss2 = memory.load32(Access::sim_state_g2_r, kSimStateAddr);
                const std::uint32_t sw2 = memory.load32(Access::sim_world_g2_r, ss2 + 4u);
                const std::uint32_t gg_w = memory.load32(Access::globals_g_r, kGameEngineGlobalsAddr);
                control.add_ecx_2098(sw2);
                memory.store32(Access::global_sim_w, gg_w + 0x28u, sim_id);
                control.call_commit_sim_entity(0x15b136u, 0x15b13bu);
            }
        }
    }
    std::uint32_t player_idx = control.zero_ebp();
    while (true) {
        const std::uint32_t ss = memory.load32(Access::sim_state_p_r, kSimStateAddr);
        const std::uint32_t role = memory.load32(Access::sim_role_p_r, ss + 8u);
        if (control.is_sim_authority(role)) {
            const std::uint32_t sw = memory.load32(Access::sim_world_p_r, ss + 4u);
            const std::uint32_t sw_ptr_addr = control.advance_edi_by_4(ss);
            const std::uint32_t sim_tbl = control.prep_alloc_sim(sw, 6u, 0x15b163u, 0x15b16bu);
            const std::uint32_t sim_id = control.call_alloc_sim(0x15b16cu, 0x15b171u);
            if (!control.is_invalid(sim_id)) {
                const std::uint32_t idx9 = control.scale_sim_index(sim_id);
                memory.store32(Access::sim_ent_p_w, sim_tbl + idx9 * 4u + 0x1cu, kInvalidDatum);
                const std::uint32_t sw2 = memory.load32(Access::sim_world_p2_r, sw_ptr_addr);
                const std::uint32_t gp_w = memory.load32(Access::globals_p_r, kGameEngineGlobalsAddr);
                const std::uint32_t signed_idx = control.sext_bp_and_add_ecx_2098(player_idx, sw2);
                memory.store32(Access::player_sim_w, gp_w + 0x2cu + signed_idx * 4u, sim_id);
                control.call_commit_sim_entity(0x15b19eu, 0x15b1a3u);
            }
        }
        player_idx = control.inc_ebp(player_idx);
        if (!control.lt_sixteen(player_idx)) break;
    }
    const std::uint32_t ge = memory.load32(Access::globals_end_r, kGameEngineGlobalsAddr);
    const std::uint32_t ete = memory.load32(Access::etype_end_r, ge + 0xc14u);
    const std::uint32_t enge = memory.load32(Access::engine_end_r, kGameEngineVtableTable + ete * 4u);
    const std::uint32_t vte = memory.load32(Access::vtable_end_r, enge);
    const std::uint32_t fne = memory.load32(Access::vtbl_end_fn_r, vte + 0x30u);
    control.call_vtable_init(fne);
    control.pop_callee_saved_and_tail();
    return Outcome::initialized_tail;
}

} // namespace ctf_activation_initialize_engine_state
} // namespace halo2::native_ctf_activation_initialize_engine_state
