#pragma once
// Native TU1.5 AI squad vocalization dialogue gate (203B60).
// Pure logic: resolves the squad entry; for vocalizations 0x77/0x78 applies
// team/game-mode suppression checks (0xC1E90 in campaign, 0x160A60 in MP,
// team != 1 otherwise) before dispatching the vocalization through 0x213D30.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_squad_dialogue_gate {

inline constexpr std::uint32_t squads_table_global = 0x52be7cu;
inline constexpr std::uint32_t game_globals_global = 0x4f3218u;
inline constexpr std::uint32_t ai_dialogue_globals_global = 0x5020c4u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t squad_stride = 0x98u;
inline constexpr std::uint16_t gated_vocalization_a = 0x77u;
inline constexpr std::uint16_t gated_vocalization_b = 0x78u;
inline constexpr std::uint16_t invalid_team = 0xffffu;
inline constexpr std::uint16_t max_campaign_teams = 0x10u;
inline constexpr std::uint32_t game_mode_campaign = 1u;
inline constexpr std::uint32_t game_mode_multiplayer = 2u;
inline constexpr std::uint32_t campaign_gate_offset = 0xc4u;
inline constexpr std::uint32_t campaign_gate_target = 0xc1e90u;
inline constexpr std::uint32_t mp_gate_target = 0x160a60u;
inline constexpr std::uint32_t vocalize_dispatch_target = 0x213d30u;

struct DatumTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DatumTable, data) == 0x44u);

struct SquadEntry {
    std::uint8_t reserved[0x76];
    std::uint8_t team_index;
};
static_assert(offsetof(SquadEntry, team_index) == 0x76u);

struct GameGlobals {
    std::uint8_t reserved[0x8];
    std::uint32_t game_mode;
};
static_assert(offsetof(GameGlobals, game_mode) == 0x8u);

namespace ai_squad_dialogue_gate {

enum class Access : unsigned {
    squads_table_read,
    squads_data_read,
    squad_team_read,
    game_globals_read,
    game_mode_read,
    ai_dialogue_globals_read,
};

enum class Outcome : unsigned {
    ungated_dispatched,
    invalid_team_suppressed,
    campaign_team_oob_suppressed,
    campaign_gate_suppressed,
    campaign_gate_dispatched,
    mp_gate_suppressed,
    mp_gate_dispatched,
    other_mode_suppressed,
    other_mode_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t squads_table = memory.load32(squads_table_read, squads_table_global);
    const std::uint32_t squads_data = memory.load32(squads_data_read, squads_table + offsetof(DatumTable, data));
    const std::uint32_t squad_ptr = frame.push_and_resolve_squad(squads_data);

    const std::uint16_t voc = frame.vocalization_index();
    if (!frame.is_gated_vocalization(voc)) {
        frame.dispatch_vocalization(vocalize_dispatch_target);
        return Outcome::ungated_dispatched;
    }

    const std::uint8_t raw_team = memory.load8(squad_team_read, squad_ptr + offsetof(SquadEntry, team_index));
    const std::uint16_t team16 = frame.sext_team(raw_team);
    if (frame.is_invalid_team(team16)) {
        frame.finish_suppressed();
        return Outcome::invalid_team_suppressed;
    }

    const std::uint32_t game_globals = memory.load32(game_globals_read, game_globals_global);
    const std::uint32_t game_mode = memory.load32(game_mode_read, game_globals + offsetof(GameGlobals, game_mode));

    if (frame.is_campaign_mode(game_mode)) {
        if (frame.is_campaign_team_oob(team16)) {
            frame.finish_suppressed();
            return Outcome::campaign_team_oob_suppressed;
        }
        const std::uint32_t dlg_globals = memory.load32(ai_dialogue_globals_read, ai_dialogue_globals_global);
        frame.call_campaign_gate(team16, dlg_globals, campaign_gate_target);
        if (frame.is_suppressed_result()) {
            frame.finish_suppressed();
            return Outcome::campaign_gate_suppressed;
        }
        frame.dispatch_vocalization(vocalize_dispatch_target);
        return Outcome::campaign_gate_dispatched;
    }

    if (frame.is_mp_mode(game_mode)) {
        frame.call_mp_gate(mp_gate_target);
        if (frame.is_suppressed_result()) {
            frame.finish_suppressed();
            return Outcome::mp_gate_suppressed;
        }
        frame.dispatch_vocalization(vocalize_dispatch_target);
        return Outcome::mp_gate_dispatched;
    }

    frame.eval_other_mode_suppression(team16);
    if (frame.is_suppressed_result()) {
        frame.finish_suppressed();
        return Outcome::other_mode_suppressed;
    }
    frame.dispatch_vocalization(vocalize_dispatch_target);
    return Outcome::other_mode_dispatched;
}

} // namespace ai_squad_dialogue_gate
} // namespace halo2::native_ai_squad_dialogue_gate
