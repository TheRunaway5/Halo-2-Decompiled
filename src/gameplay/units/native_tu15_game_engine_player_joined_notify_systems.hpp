#pragma once
// Native TU1.5 game-engine player-joined notification (15A950).
// Invokes the active game engine's virtual on_player_joined callback (+0x20),
// emits a player-joined game event (0x18) when not in mode 4, runs departure
// remap (19AE70), and optionally updates the 15-bit join round counter in the
// player stat table at 0x51EEF4.
#include <cstddef>
#include <cstdint>

namespace halo2::native_game_engine_player_joined_notify {

inline constexpr std::uint32_t kGameEngineGlobalsPtrAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTableAddr = 0x56dfa0u;
inline constexpr std::uint32_t kGameModeGlobalsPtrAddr = 0x4f3218u;
inline constexpr std::uint32_t kPlayersTablePtrAddr = 0x4f54f4u;
inline constexpr std::uint32_t kStatsActiveAddr = 0x51dfa0u;
inline constexpr std::uint32_t kStatsLockedAddr = 0x51dfa1u;
inline constexpr std::uint32_t kPrimaryRoundCountAddr = 0x47a388u;
inline constexpr std::uint32_t kSecondaryRoundCountAddr = 0x47a38au;
inline constexpr std::uint32_t kPlayerStatsTableAddr = 0x51eef4u;

inline constexpr std::uint32_t kStackFrameSize = 0x28u;
inline constexpr std::uint32_t kLocalFlagStackOff = 0xfu;
inline constexpr std::uint32_t kEventBufStackOff = 0x10u;
inline constexpr std::uint8_t kSinglePlayerMode = 0x4u;
inline constexpr std::uint8_t kNotifyHookBitMask = 0x1u;
inline constexpr std::uint32_t kPlayerIndexMask = 0xffffu;
inline constexpr std::uint32_t kPlayerEntryStride = 0x21cu;
inline constexpr std::uint32_t kPlayerStatStride = 0x36au;
inline constexpr std::uint32_t kEventKindPlayerJoined = 0x18u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint32_t kLow15BitsMask = 0x7fffu;

inline constexpr std::uint32_t kPreEngineHookTarget = 0x15abc0u;
inline constexpr std::uint32_t kNotifyAudioEventTarget = 0xb1e80u;
inline constexpr std::uint32_t kPostGameEventTarget = 0x1a8740u;
inline constexpr std::uint32_t kDepartureRemapTarget = 0x19ae70u;

struct GameEngineGlobals {
    std::byte pad0[0xc14];
    std::uint32_t engine_type;
};
static_assert(offsetof(GameEngineGlobals, engine_type) == 0xc14u);

struct GameModeGlobals {
    std::byte pad0[0xc];
    std::uint8_t mode;
    std::byte pad1[0x177];
    std::uint8_t flags;
};
static_assert(offsetof(GameModeGlobals, mode) == 0xcu);
static_assert(offsetof(GameModeGlobals, flags) == 0x184u);

struct GameEngineVtable {
    std::byte pad0[0x20];
    std::uint32_t on_player_joined_fn;
};
static_assert(offsetof(GameEngineVtable, on_player_joined_fn) == 0x20u);

struct PlayersDatumTable {
    std::byte pad0[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayersDatumTable, data_ptr) == 0x44u);

struct PlayerDatum {
    std::byte pad0[0xc0];
    std::int8_t team_index;
};
static_assert(offsetof(PlayerDatum, team_index) == 0xc0u);

struct game_engine_player_joined_notify {
    enum class Access : unsigned {
        engine_globals_init_read,
        engine_type_init_read,
        engine_obj_init_read,
        game_mode_ptr_init_read,
        game_mode_init_read,
        game_mode_flags_read,
        local_flag_write,
        engine_type_vcall_read,
        engine_obj_vcall_read,
        engine_vtable_ptr_read,
        vtable_on_joined_read,
        players_table_read,
        event_field00_write,
        event_field1c_write,
        players_data_read,
        game_mode_ptr_event_read,
        event_team_init_write,
        event_kind_write,
        event_field08_write,
        event_field14_write,
        event_field18_write,
        event_field20_write,
        event_player_write,
        player_team_read,
        game_mode_event_read,
        event_team_write,
        stats_active_read,
        stats_locked_read,
        primary_round_read,
        secondary_round_read,
        stat_word_read,
    };

    enum class Outcome : unsigned {
        no_game_engine,
        notified_sp_no_stats,
        notified_mp_no_stats,
        notified_stats_primary_round,
        notified_stats_secondary_round,
        notified_stats_clamped_one,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue_push_ebp(kStackFrameSize);
        const std::uint32_t eng_g = memory.load32(Access::engine_globals_init_read, kGameEngineGlobalsPtrAddr);
        const std::uint32_t handle = abi.push_edi_save_handle();
        const std::uint32_t eng_type = memory.load32(Access::engine_type_init_read, eng_g + offsetof(GameEngineGlobals, engine_type));
        const std::uint32_t eng_obj = memory.load32(Access::engine_obj_init_read, kGameEngineVtableTableAddr + eng_type * 4u);
        if (!abi.is_nonzero32(eng_obj)) {
            abi.finish_no_esi(kStackFrameSize);
            return Outcome::no_game_engine;
        }
        const std::uint32_t gm = memory.load32(Access::game_mode_ptr_init_read, kGameModeGlobalsPtrAddr);
        const std::uint8_t mode = memory.load8(Access::game_mode_init_read, gm + offsetof(GameModeGlobals, mode));
        const std::uint32_t pidx = abi.push_esi_mask_index(handle, kPlayerIndexMask);
        if (!abi.is_equal8(mode, kSinglePlayerMode)) {
            const std::uint8_t gm_fl = memory.load8(Access::game_mode_flags_read, gm + offsetof(GameModeGlobals, flags));
            const std::uint8_t masked = abi.mask_mode_flag(gm_fl, kNotifyHookBitMask);
            memory.store8(Access::local_flag_write, abi.esp_val() + kLocalFlagStackOff, masked);
            if (!abi.last_zf()) {
                abi.call_pre_engine_hook(kPreEngineHookTarget);
            }
        }
        const std::uint32_t eng_type2 = memory.load32(Access::engine_type_vcall_read, eng_g + offsetof(GameEngineGlobals, engine_type));
        const std::uint32_t eng_obj2 = memory.load32(Access::engine_obj_vcall_read, kGameEngineVtableTableAddr + eng_type2 * 4u);
        const std::uint32_t vtbl = memory.load32(Access::engine_vtable_ptr_read, eng_obj2);
        abi.push_handle_for_vcall(handle);
        const std::uint32_t fn = memory.load32(Access::vtable_on_joined_read, vtbl + offsetof(GameEngineVtable, on_player_joined_fn));
        abi.call_vtable_on_joined(fn);

        const std::uint32_t ptbl = memory.load32(Access::players_table_read, kPlayersTablePtrAddr);
        const std::uint32_t poff = abi.prepare_event_init(pidx, kPlayerEntryStride);
        const std::uint32_t ev = abi.esp_val() + kEventBufStackOff;
        memory.store32(Access::event_field00_write, ev + 0x00u, 0u);
        memory.store32(Access::event_field1c_write, ev + 0x1cu, 0u);
        const std::uint32_t pdata = memory.load32(Access::players_data_read, ptbl + offsetof(PlayersDatumTable, data_ptr));
        const std::uint32_t gm2 = memory.load32(Access::game_mode_ptr_event_read, kGameModeGlobalsPtrAddr);
        memory.store32(Access::event_team_init_write, ev + 0x10u, kInvalidDatum);
        memory.store32(Access::event_kind_write, ev + 0x04u, kEventKindPlayerJoined);
        memory.store32(Access::event_field08_write, ev + 0x08u, kInvalidDatum);
        memory.store32(Access::event_field14_write, ev + 0x14u, kInvalidDatum);
        memory.store32(Access::event_field18_write, ev + 0x18u, kInvalidDatum);
        memory.store16(Access::event_field20_write, ev + 0x20u, 0xffffu);
        memory.store32(Access::event_player_write, ev + 0x0cu, handle);

        const std::uint8_t team_raw = memory.load8(Access::player_team_read, poff + pdata + offsetof(PlayerDatum, team_index));
        const std::uint32_t team_sext = abi.sext_team(team_raw);
        const std::uint8_t mode2 = memory.load8(Access::game_mode_event_read, gm2 + offsetof(GameModeGlobals, mode));
        const bool is_sp = abi.is_equal8(mode2, kSinglePlayerMode);
        memory.store32(Access::event_team_write, ev + 0x10u, team_sext);
        if (!is_sp) {
            abi.dispatch_joined_events(ev, kNotifyAudioEventTarget, kPostGameEventTarget);
        }
        abi.call_departure_remap(kDepartureRemapTarget);

        const std::uint8_t stats_act = memory.load8(Access::stats_active_read, kStatsActiveAddr);
        if (!abi.is_nonzero8(stats_act)) {
            abi.finish_with_esi(kStackFrameSize);
            return is_sp ? Outcome::notified_sp_no_stats : Outcome::notified_mp_no_stats;
        }
        const std::uint8_t stats_lck = memory.load8(Access::stats_locked_read, kStatsLockedAddr);
        if (abi.is_nonzero8(stats_lck)) {
            abi.finish_with_esi(kStackFrameSize);
            return is_sp ? Outcome::notified_sp_no_stats : Outcome::notified_mp_no_stats;
        }
        const bool idx_is_invalid = abi.compare_index_invalid(pidx);
        const std::uint32_t primary_round = memory.load16(Access::primary_round_read, kPrimaryRoundCountAddr);
        const std::uint32_t secondary_round = memory.load16(Access::secondary_round_read, kSecondaryRoundCountAddr);
        if (idx_is_invalid) {
            abi.finish_with_esi(kStackFrameSize);
            return is_sp ? Outcome::notified_sp_no_stats : Outcome::notified_mp_no_stats;
        }
        const std::uint32_t stat_addr = abi.compute_stat_entry_addr(pidx, kPlayerStatStride, kPlayerStatsTableAddr);
        Outcome out = Outcome::notified_stats_primary_round;
        if (!abi.is_signed_gt_one(primary_round)) {
            if (abi.select_secondary_or_one(secondary_round)) {
                out = Outcome::notified_stats_secondary_round;
            } else {
                out = Outcome::notified_stats_clamped_one;
            }
        }
        abi.zero_ecx();
        const std::uint16_t cur_word = memory.load16(Access::stat_word_read, stat_addr);
        abi.apply_low15_xor_rmw(stat_addr, cur_word, kLow15BitsMask);
        abi.finish_with_esi(kStackFrameSize);
        return out;
    }
};

} // namespace halo2::native_game_engine_player_joined_notify
