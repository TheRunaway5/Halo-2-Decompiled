#pragma once
// Native TU1.5 game-engine player-left notification (15A860).
// Invokes the active game engine's virtual on_player_left callback (+0x1C),
// posts a player-left game event (0x0B) via 1A8740, runs departure remap
// (19AE70), and clears flag 0x200 on the player's engine object if present.
#include <cstddef>
#include <cstdint>

namespace halo2::native_game_engine_player_left_notify {

inline constexpr std::uint32_t kGameEngineGlobalsPtrAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTableAddr = 0x56dfa0u;
inline constexpr std::uint32_t kGameModeGlobalsPtrAddr = 0x4f3218u;
inline constexpr std::uint32_t kPlayersTablePtrAddr = 0x4f54f4u;

inline constexpr std::uint32_t kStackFrameSize = 0x28u;
inline constexpr std::uint32_t kLocalFlagStackOff = 0x7u;
inline constexpr std::uint32_t kEventBufStackOff = 0xcu;
inline constexpr std::uint8_t kSinglePlayerMode = 0x4u;
inline constexpr std::uint8_t kNotifyHookBitMask = 0x1u;
inline constexpr std::uint32_t kPlayerIndexMask = 0xffffu;
inline constexpr std::uint32_t kPlayerEntryStride = 0x21cu;
inline constexpr std::uint32_t kEventKindPlayerLeft = 0xbu;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint32_t kObjectClearFlag = 0x200u;

inline constexpr std::uint32_t kPreEngineHookTarget = 0x15abc0u;
inline constexpr std::uint32_t kPostGameEventTarget = 0x1a8740u;
inline constexpr std::uint32_t kDepartureRemapTarget = 0x19ae70u;
inline constexpr std::uint32_t kClearObjectFlagTarget = 0xb7e50u;

struct GameEngineGlobals {
    std::byte pad0[0x2c];
    std::uint32_t player_object_handles[16];
    std::byte pad1[0xba8];
    std::uint32_t engine_type;
};
static_assert(offsetof(GameEngineGlobals, player_object_handles) == 0x2cu);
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
    std::byte pad0[0x1c];
    std::uint32_t on_player_left_fn;
};
static_assert(offsetof(GameEngineVtable, on_player_left_fn) == 0x1cu);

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

struct game_engine_player_left_notify {
    enum class Access : unsigned {
        engine_globals_init_read,
        engine_type_init_read,
        engine_obj_init_read,
        game_mode_ptr_read,
        game_mode_read,
        game_mode_flags_read,
        local_flag_write,
        engine_type_vcall_read,
        engine_obj_vcall_read,
        engine_vtable_ptr_read,
        vtable_on_left_read,
        players_table_read,
        players_data_read,
        event_team_init_write,
        event_field00_write,
        event_kind_write,
        event_field08_write,
        event_field14_write,
        event_field18_write,
        event_field1c_write,
        event_field20_write,
        event_player_write,
        player_team_read,
        event_team_write,
        engine_globals_post_read,
        engine_type_post_read,
        engine_obj_post_read,
        player_object_handle_read,
    };

    enum class Outcome : unsigned {
        no_game_engine,
        notified_no_object_clear,
        notified_with_pre_hook,
        notified_and_cleared_object,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue(kStackFrameSize);
        const std::uint32_t eng_g = memory.load32(Access::engine_globals_init_read, kGameEngineGlobalsPtrAddr);
        const std::uint32_t eng_type = memory.load32(Access::engine_type_init_read, eng_g + offsetof(GameEngineGlobals, engine_type));
        const std::uint32_t eng_obj = memory.load32(Access::engine_obj_init_read, kGameEngineVtableTableAddr + eng_type * 4u);
        if (!abi.is_nonzero32(eng_obj)) {
            abi.finish_no_ebx(kStackFrameSize);
            return Outcome::no_game_engine;
        }
        const std::uint32_t gm = memory.load32(Access::game_mode_ptr_read, kGameModeGlobalsPtrAddr);
        const std::uint8_t mode = memory.load8(Access::game_mode_read, gm + offsetof(GameModeGlobals, mode));
        bool ran_pre_hook = false;
        if (!abi.is_equal8(mode, kSinglePlayerMode)) {
            const std::uint8_t gm_fl = memory.load8(Access::game_mode_flags_read, gm + offsetof(GameModeGlobals, flags));
            const std::uint8_t masked = abi.mask_mode_flag(gm_fl, kNotifyHookBitMask);
            memory.store8(Access::local_flag_write, abi.esp_val() + kLocalFlagStackOff, masked);
            if (!abi.last_zf()) {
                abi.call_pre_engine_hook(kPreEngineHookTarget);
                ran_pre_hook = true;
            }
        }
        const std::uint32_t eng_type2 = memory.load32(Access::engine_type_vcall_read, eng_g + offsetof(GameEngineGlobals, engine_type));
        const std::uint32_t eng_obj2 = memory.load32(Access::engine_obj_vcall_read, kGameEngineVtableTableAddr + eng_type2 * 4u);
        const std::uint32_t vtbl = memory.load32(Access::engine_vtable_ptr_read, eng_obj2);
        abi.push_ebx_and_player();
        const std::uint32_t fn = memory.load32(Access::vtable_on_left_read, vtbl + offsetof(GameEngineVtable, on_player_left_fn));
        abi.call_vtable_on_left(fn);

        const std::uint32_t ptbl = memory.load32(Access::players_table_read, kPlayersTablePtrAddr);
        const std::uint32_t pdata = memory.load32(Access::players_data_read, ptbl + offsetof(PlayersDatumTable, data_ptr));
        const std::uint32_t poff = abi.compute_player_offset(kPlayerIndexMask, kPlayerEntryStride);
        const std::uint32_t ev = abi.esp_val() + kEventBufStackOff;
        memory.store32(Access::event_team_init_write, ev + 0x10u, kInvalidDatum);
        memory.store32(Access::event_field00_write, ev + 0x00u, 0u);
        memory.store32(Access::event_kind_write, ev + 0x04u, kEventKindPlayerLeft);
        memory.store32(Access::event_field08_write, ev + 0x08u, kInvalidDatum);
        memory.store32(Access::event_field14_write, ev + 0x14u, kInvalidDatum);
        memory.store32(Access::event_field18_write, ev + 0x18u, kInvalidDatum);
        memory.store32(Access::event_field1c_write, ev + 0x1cu, 0u);
        memory.store16(Access::event_field20_write, ev + 0x20u, 0xffffu);
        memory.store32(Access::event_player_write, ev + 0x0cu, abi.esi_val());

        const std::uint8_t team_raw = memory.load8(Access::player_team_read, poff + pdata + offsetof(PlayerDatum, team_index));
        const std::uint32_t team_sext = abi.sext_team_and_set_event_ptr(team_raw, ev);
        memory.store32(Access::event_team_write, ev + 0x10u, team_sext);
        abi.post_event_and_remap(kPostGameEventTarget, kDepartureRemapTarget);

        const std::uint32_t eng_g2 = memory.load32(Access::engine_globals_post_read, kGameEngineGlobalsPtrAddr);
        const std::uint32_t eng_type3 = memory.load32(Access::engine_type_post_read, eng_g2 + offsetof(GameEngineGlobals, engine_type));
        const std::uint32_t eng_obj3 = memory.load32(Access::engine_obj_post_read, kGameEngineVtableTableAddr + eng_type3 * 4u);
        bool cleared_obj = false;
        if (abi.is_nonzero32(eng_obj3)) {
            const std::uint32_t sidx = abi.sext_player_low16();
            const std::uint32_t obj_h = memory.load32(Access::player_object_handle_read,
                eng_g2 + offsetof(GameEngineGlobals, player_object_handles) + sidx * 4u);
            if (!abi.is_invalid_handle(obj_h)) {
                abi.clear_object_flag(obj_h, kObjectClearFlag, kClearObjectFlagTarget);
                cleared_obj = true;
            }
        }
        abi.finish_with_ebx(kStackFrameSize);
        if (cleared_obj) return Outcome::notified_and_cleared_object;
        return ran_pre_hook ? Outcome::notified_with_pre_hook : Outcome::notified_no_object_clear;
    }
};

} // namespace halo2::native_game_engine_player_left_notify
