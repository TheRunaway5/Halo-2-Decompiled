#pragma once
// Native TU1.5 full player departure teardown (155920).
// Detaches a departing player's controlled unit, clears AI/bot owner handles
// in mode 4, notifies player/session subsystems (14F620, 6A9A0), unbinds local
// user and controller slots, marks the player departed with timestamp,
// decrements the active player count, and calls game_engine_player_left_notify (15A860).
#include <cstddef>
#include <cstdint>

namespace halo2::native_player_departure_teardown {

inline constexpr std::uint32_t kPlayersTablePtrAddr = 0x4f54f4u;
inline constexpr std::uint32_t kObjectsTablePtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kGameModeGlobalsPtrAddr = 0x4f3218u;
inline constexpr std::uint32_t kNetSessionActiveAddr = 0x4dc040u;
inline constexpr std::uint32_t kNetSessionSuppressedAddr = 0x4dc04bu;
inline constexpr std::uint32_t kNetSessionContextAddr = 0x4dc04cu;
inline constexpr std::uint32_t kPlayerMappingPtrAddr = 0x4f54f0u;
inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;

inline constexpr std::uint32_t kStackFrameSize = 0x14u;
inline constexpr std::uint32_t kArgHandleInitStackOff = 0x20u;
inline constexpr std::uint32_t kArgHandleFinalStackOff = 0x28u;
inline constexpr std::uint32_t kIterPtrStackOff = 0x14u;
inline constexpr std::uint32_t kIterResultStackOff = 0x10u;
inline constexpr std::uint32_t kPlayerIndexMask = 0xffffu;
inline constexpr std::uint32_t kPlayerEntryStride = 0x21cu;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;
inline constexpr std::uint16_t kInvalidSlot16 = 0xffffu;
inline constexpr std::uint8_t kUnitDepartingFlag = 0x4u;
inline constexpr std::uint8_t kSinglePlayerMode = 0x4u;
inline constexpr std::uint32_t kIterMagicTag = 0x86868686u;
inline constexpr std::uint32_t kIterFilterType = 0x3u;
inline constexpr std::uint8_t kPlayerDepartedFlag = 0x2u;
inline constexpr std::uint32_t kClearActiveMask16 = 0xfffeu;
inline constexpr std::uint32_t kStackPopBytes = 4u;

inline constexpr std::uint32_t kDetachUnitTarget = 0xb9390u;
inline constexpr std::uint32_t kNextActorTarget = 0xbcee0u;
inline constexpr std::uint32_t kPlayerPreLeaveTarget = 0x14f620u;
inline constexpr std::uint32_t kClearSessionMaskTarget = 0x6a9a0u;
inline constexpr std::uint32_t kUnbindUserInputTarget = 0x18a0c0u;
inline constexpr std::uint32_t kUnbindUserProfileTarget = 0x16b16au;
inline constexpr std::uint32_t kGameEngineLeftTarget = 0x15a860u;

struct DatumTable {
    std::byte pad0[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct ObjectSlot {
    std::byte pad0[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectSlot, object_ptr) == 0x8u);

struct UnitObject {
    std::byte pad0[0x10a];
    std::uint8_t control_block;
    std::uint8_t control_flags;
};
static_assert(offsetof(UnitObject, control_block) == 0x10au);
static_assert(offsetof(UnitObject, control_flags) == 0x10bu);

struct GameModeGlobals {
    std::byte pad0[0xc];
    std::uint8_t mode;
};
static_assert(offsetof(GameModeGlobals, mode) == 0xcu);

struct ActorDatum {
    std::byte pad0[0x2a8];
    std::uint32_t owner_player_handle;
};
static_assert(offsetof(ActorDatum, owner_player_handle) == 0x2a8u);

struct PlayerDatum {
    std::uint16_t salt;
    std::uint16_t flags;
    std::byte pad0[0xc];
    std::uint32_t departure_tick;
    std::uint32_t machine_id_lo;
    std::uint16_t machine_id_hi;
    std::uint16_t machine_index;
    std::uint16_t field_1c;
    std::uint16_t pad1;
    std::uint32_t field_20;
    std::uint32_t controller_index;
    std::int16_t local_user_index;
    std::uint16_t pad2;
    std::uint32_t unit_handle;
    std::uint32_t dead_unit_handle;
};
static_assert(offsetof(PlayerDatum, flags) == 0x2u);
static_assert(offsetof(PlayerDatum, departure_tick) == 0x10u);
static_assert(offsetof(PlayerDatum, machine_id_lo) == 0x14u);
static_assert(offsetof(PlayerDatum, machine_id_hi) == 0x18u);
static_assert(offsetof(PlayerDatum, machine_index) == 0x1au);
static_assert(offsetof(PlayerDatum, field_1c) == 0x1cu);
static_assert(offsetof(PlayerDatum, field_20) == 0x20u);
static_assert(offsetof(PlayerDatum, controller_index) == 0x24u);
static_assert(offsetof(PlayerDatum, local_user_index) == 0x28u);
static_assert(offsetof(PlayerDatum, unit_handle) == 0x2cu);
static_assert(offsetof(PlayerDatum, dead_unit_handle) == 0x30u);

struct PlayerMappingGlobals {
    std::uint32_t active_player_count;
    std::uint32_t pad0;
    std::uint16_t local_user_count;
    std::uint16_t controller_count;
    std::uint32_t local_user_players[4];
    std::uint32_t controller_players[4];
};
static_assert(offsetof(PlayerMappingGlobals, active_player_count) == 0x0u);
static_assert(offsetof(PlayerMappingGlobals, local_user_count) == 0x8u);
static_assert(offsetof(PlayerMappingGlobals, controller_count) == 0xau);
static_assert(offsetof(PlayerMappingGlobals, local_user_players) == 0xcu);
static_assert(offsetof(PlayerMappingGlobals, controller_players) == 0x1cu);

struct GameTimeGlobals {
    std::byte pad0[0x8];
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x8u);

struct player_departure_teardown {
    enum class Access : unsigned {
        players_table_init_read,
        arg_handle_init_read,
        players_data_init_read,
        unit_handle_read,
        objects_table_read,
        objects_data_read,
        unit_ptr_read,
        game_mode_ptr_read,
        game_mode_read,
        iter_magic_write,
        iter_type_write,
        iter_pad_b_write,
        iter_pad_w_write,
        iter_cursor_write,
        iter_result_init_write,
        actor_owner_read,
        actor_owner_clear_write,
        iter_result_loop_write,
        dead_unit_clear_write,
        net_active_read,
        net_suppressed_read,
        net_context_read,
        players_table_unbind_read,
        machine_idx_clear_write,
        machine_id_lo_clear_write,
        machine_id_hi_clear_write,
        field1c_clear_write,
        field20_clear_write,
        players_data_user_read,
        local_user_init_read,
        local_user_profile_read,
        local_user_clear_read,
        player_mapping_user_read,
        mapping_user_slot_clear_write,
        local_user_clear_write,
        player_mapping_no_user_read,
        players_table_ctrl_read,
        players_data_ctrl_read,
        controller_idx_read,
        mapping_ctrl_slot_clear_write,
        controller_idx_clear_write,
        game_time_ptr_read,
        game_time_tick_read,
        arg_handle_final_read,
        player_flags_word_read,
        departure_tick_write,
        player_flags_word_write,
    };

    enum class Outcome : unsigned {
        minimal_teardown,
        teardown_with_unit_and_sp_actors,
        teardown_with_net_and_local_bindings,
        teardown_full_all_paths,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t ptbl = memory.load32(Access::players_table_init_read, kPlayersTablePtrAddr);
        abi.prologue_alloc(kStackFrameSize);
        const std::uint32_t handle = memory.load32(Access::arg_handle_init_read, abi.esp_val() + kArgHandleInitStackOff);
        const std::uint32_t poff = abi.compute_player_offset(handle, kPlayerIndexMask, kPlayerEntryStride);
        const std::uint32_t pdata = memory.load32(Access::players_data_init_read, ptbl + offsetof(DatumTable, data_ptr));
        const std::uint32_t unit_h = memory.load32(Access::unit_handle_read, pdata + poff + offsetof(PlayerDatum, unit_handle));
        const std::uint32_t player = abi.finish_player_ptr(pdata, poff);

        bool had_unit = false;
        if (!abi.is_invalid32(unit_h)) {
            const std::uint32_t otbl = memory.load32(Access::objects_table_read, kObjectsTablePtrAddr);
            const std::uint32_t odata = memory.load32(Access::objects_data_read, otbl + offsetof(DatumTable, data_ptr));
            const std::uint32_t oslot = abi.compute_object_slot_mul3(unit_h, kPlayerIndexMask);
            const std::uint32_t unit_ptr = memory.load32(Access::unit_ptr_read, odata + oslot * 4u + offsetof(ObjectSlot, object_ptr));
            abi.set_unit_departing_rmw(unit_ptr + offsetof(UnitObject, control_flags), kUnitDepartingFlag);
            abi.detach_unit(unit_ptr, offsetof(UnitObject, control_block), kDetachUnitTarget);
            had_unit = true;
        }

        const std::uint32_t gm = memory.load32(Access::game_mode_ptr_read, kGameModeGlobalsPtrAddr);
        const std::uint8_t mode = memory.load8(Access::game_mode_read, gm + offsetof(GameModeGlobals, mode));
        bool had_sp_actors = false;
        if (abi.is_equal8(mode, kSinglePlayerMode)) {
            abi.push_iter_ptr_initial(kIterPtrStackOff);
            const std::uint32_t sp = abi.esp_val();
            memory.store32(Access::iter_magic_write, sp + 0x24u, kIterMagicTag);
            memory.store32(Access::iter_type_write, sp + 0x18u, kIterFilterType);
            memory.store8(Access::iter_pad_b_write, sp + 0x1cu, 0u);
            memory.store16(Access::iter_pad_w_write, sp + 0x1eu, 0u);
            memory.store32(Access::iter_cursor_write, sp + 0x20u, kInvalidDatum);
            std::uint32_t actor = abi.call_next_actor_initial(kNextActorTarget);
            const bool first_nz = abi.is_nonzero32(actor);
            memory.store32(Access::iter_result_init_write, abi.esp_val() + kIterResultStackOff, actor);
            if (first_nz) {
                had_sp_actors = true;
                for (;;) {
                    const std::uint32_t owner_h = memory.load32(Access::actor_owner_read, actor + offsetof(ActorDatum, owner_player_handle));
                    if (abi.is_equal32(owner_h, handle)) {
                        memory.store32(Access::actor_owner_clear_write, actor + offsetof(ActorDatum, owner_player_handle), kInvalidDatum);
                    }
                    actor = abi.call_next_actor_loop(kIterPtrStackOff, kNextActorTarget);
                    const bool next_nz = abi.is_nonzero32(actor);
                    memory.store32(Access::iter_result_loop_write, abi.esp_val() + kIterResultStackOff, actor);
                    if (!next_nz) break;
                }
            }
        }

        abi.call_player_pre_leave(handle, kPlayerPreLeaveTarget);
        memory.store32(Access::dead_unit_clear_write, player + offsetof(PlayerDatum, dead_unit_handle), kInvalidDatum);

        bool cleared_net = false;
        const std::uint8_t net_act = memory.load8(Access::net_active_read, kNetSessionActiveAddr);
        if (abi.is_nonzero8(net_act)) {
            const std::uint8_t net_sup = memory.load8(Access::net_suppressed_read, kNetSessionSuppressedAddr);
            if (!abi.is_nonzero8(net_sup)) {
                const std::uint32_t net_ctx = memory.load32(Access::net_context_read, kNetSessionContextAddr);
                abi.call_clear_session_mask(handle, net_ctx, kClearSessionMaskTarget);
                cleared_net = true;
            }
        }

        const std::uint32_t ptbl2 = memory.load32(Access::players_table_unbind_read, kPlayersTablePtrAddr);
        memory.store16(Access::machine_idx_clear_write, player + offsetof(PlayerDatum, machine_index), kInvalidSlot16);
        const std::uint32_t mid_addr = abi.zero_eax_and_machine_id_addr(player, offsetof(PlayerDatum, machine_id_lo));
        memory.store32(Access::machine_id_lo_clear_write, mid_addr + 0x0u, 0u);
        memory.store16(Access::machine_id_hi_clear_write, mid_addr + 0x4u, 0u);
        memory.store16(Access::field1c_clear_write, player + offsetof(PlayerDatum, field_1c), kInvalidSlot16);
        memory.store32(Access::field20_clear_write, player + offsetof(PlayerDatum, field_20), kInvalidDatum);

        const std::uint32_t pdata2 = memory.load32(Access::players_data_user_read, ptbl2 + offsetof(DatumTable, data_ptr));
        const std::uint16_t user_idx16 = memory.load16(Access::local_user_init_read, pdata2 + poff + offsetof(PlayerDatum, local_user_index));
        const std::uint32_t player_user = abi.add_player_user_ptr(pdata2, poff);

        std::uint32_t pmap = 0u;
        bool unbound_local = false;
        if (!abi.is_invalid16(user_idx16)) {
            abi.unbind_user_input(user_idx16, kUnbindUserInputTarget);
            const std::uint16_t u2 = memory.load16(Access::local_user_profile_read, player_user + offsetof(PlayerDatum, local_user_index));
            abi.unbind_user_profile(u2, kUnbindUserProfileTarget);
            const std::uint16_t u3 = memory.load16(Access::local_user_clear_read, player_user + offsetof(PlayerDatum, local_user_index));
            const std::uint32_t u3_sext = abi.sext_user_slot(u3);
            pmap = memory.load32(Access::player_mapping_user_read, kPlayerMappingPtrAddr);
            memory.store32(Access::mapping_user_slot_clear_write,
                pmap + offsetof(PlayerMappingGlobals, local_user_players) + u3_sext * 4u, kInvalidDatum);
            abi.dec_local_user_count_rmw(pmap + offsetof(PlayerMappingGlobals, local_user_count));
            memory.store16(Access::local_user_clear_write, player_user + offsetof(PlayerDatum, local_user_index), kInvalidSlot16);
            unbound_local = true;
        } else {
            pmap = memory.load32(Access::player_mapping_no_user_read, kPlayerMappingPtrAddr);
        }

        const std::uint32_t ptbl3 = memory.load32(Access::players_table_ctrl_read, kPlayersTablePtrAddr);
        const std::uint32_t pdata3 = memory.load32(Access::players_data_ctrl_read, ptbl3 + offsetof(DatumTable, data_ptr));
        const std::uint32_t ctrl_idx = memory.load32(Access::controller_idx_read, pdata3 + poff + offsetof(PlayerDatum, controller_index));
        const std::uint32_t player_ctrl = abi.add_player_ctrl_ptr(pdata3, poff);
        if (!abi.is_invalid32(ctrl_idx)) {
            memory.store32(Access::mapping_ctrl_slot_clear_write,
                pmap + offsetof(PlayerMappingGlobals, controller_players) + ctrl_idx * 4u, kInvalidDatum);
            abi.dec_controller_count_rmw(pmap + offsetof(PlayerMappingGlobals, controller_count));
            memory.store32(Access::controller_idx_clear_write, player_ctrl + offsetof(PlayerDatum, controller_index), kInvalidDatum);
            unbound_local = true;
        }

        abi.mark_player_departed_rmw(player + offsetof(PlayerDatum, flags), kPlayerDepartedFlag);
        const std::uint32_t gt = memory.load32(Access::game_time_ptr_read, kGameTimeGlobalsPtrAddr);
        const std::uint32_t tick = memory.load32(Access::game_time_tick_read, gt + offsetof(GameTimeGlobals, tick_count));
        (void)memory.load32(Access::arg_handle_final_read, abi.esp_val() + kArgHandleFinalStackOff);
        abi.zero_ecx();
        const std::uint16_t fl_word = memory.load16(Access::player_flags_word_read, player + offsetof(PlayerDatum, flags));
        memory.store32(Access::departure_tick_write, player + offsetof(PlayerDatum, departure_tick), tick);
        const std::uint16_t next_fl = abi.clear_active_bit(fl_word, kClearActiveMask16);
        memory.store16(Access::player_flags_word_write, player + offsetof(PlayerDatum, flags), next_fl);
        abi.dec_active_player_count_rmw(pmap + offsetof(PlayerMappingGlobals, active_player_count));
        abi.notify_game_engine_left_and_finish(kGameEngineLeftTarget, kStackFrameSize, kStackPopBytes);

        if (had_unit && had_sp_actors && cleared_net && unbound_local) return Outcome::teardown_full_all_paths;
        if (had_unit || had_sp_actors) return Outcome::teardown_with_unit_and_sp_actors;
        if (cleared_net || unbound_local) return Outcome::teardown_with_net_and_local_bindings;
        return Outcome::minimal_teardown;
    }
};

} // namespace halo2::native_player_departure_teardown
