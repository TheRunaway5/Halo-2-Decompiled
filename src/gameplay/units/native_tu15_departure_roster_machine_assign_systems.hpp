#pragma once
// Native TU1.5 departure roster machine-slot assignment (19DD10).
// Snapshots the 96-byte machine-ID table from player mapping globals onto the
// stack, maps all active players to existing machine slots (pass 1), then
// allocates machine slots for any remaining unassigned active players (pass 2).
#include <cstddef>
#include <cstdint>

namespace halo2::native_departure_roster_machine_assign {

inline constexpr std::uint32_t kPlayerMappingPtrAddr = 0x4f54f0u;
inline constexpr std::uint32_t kPlayersTablePtrAddr = 0x4f54f4u;
inline constexpr std::uint32_t kMachineIdCopyDwords = 0x18u;
inline constexpr std::uint32_t kStackFrameSize = 0x60u;
inline constexpr std::uint32_t kLocalMachineIdsOff = 0x10u;
inline constexpr std::uint32_t kArgTableStackOff = 0x74u;
inline constexpr std::uint32_t kRosterMachineByteOff = 0x385u;
inline constexpr std::uint32_t kRosterEntryStride = 0xa4u;
inline constexpr std::uint32_t kMaxPlayers = 0x10u;
inline constexpr std::uint32_t kInvalidSlot32 = 0xffffffffu;
inline constexpr std::uint16_t kInvalidMachineIdx = 0xffffu;
inline constexpr std::uint8_t kUnassignedSlotByte = 0xffu;
inline constexpr std::uint32_t kStackPopBytes = 4u;

inline constexpr std::uint32_t kFindMachineSlotTarget = 0x19dc50u;
inline constexpr std::uint32_t kAllocateMachineSlotTarget = 0x19dbf0u;

struct PlayerMappingGlobals {
    std::byte pad0[0x30];
    std::uint32_t machine_ids[kMachineIdCopyDwords];
};
static_assert(offsetof(PlayerMappingGlobals, machine_ids) == 0x30u);

struct PlayersDatumTable {
    std::byte pad0[0x24];
    std::uint32_t element_size;
    std::byte pad1[0x10];
    std::uint32_t max_count;
    std::byte pad2[0x8];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayersDatumTable, element_size) == 0x24u);
static_assert(offsetof(PlayersDatumTable, max_count) == 0x38u);
static_assert(offsetof(PlayersDatumTable, data_ptr) == 0x44u);

struct PlayerDatum {
    std::uint16_t salt;
    std::byte pad0[0x18];
    std::uint16_t machine_index;
};
static_assert(offsetof(PlayerDatum, salt) == 0x0u);
static_assert(offsetof(PlayerDatum, machine_index) == 0x1au);

struct departure_roster_machine_assign {
    enum class Access : unsigned {
        player_mapping_ptr_read,
        copy_machine_ids_read,
        copy_machine_ids_write,
        arg_table_init_read,
        pass1_players_table_read,
        pass1_max_count_read,
        pass1_stride_read,
        pass1_data_read,
        pass1_salt_read,
        pass1_machine_idx_read,
        pass1_slot_write,
        pass2_players_table_read,
        pass2_max_count_read,
        pass2_stride_read,
        pass2_data_read,
        pass2_salt_read,
        pass2_machine_idx_read,
        pass2_existing_slot_read,
        pass2_find_slot_write,
        pass2_alloc_machine_idx_read,
        pass2_alloc_arg_table_read,
        pass2_alloc_reload_table_read,
        pass2_alloc_slot_write,
    };

    enum class Outcome : unsigned {
        no_active_players,
        assigned_existing_only,
        allocated_new_slots,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue(kStackFrameSize);
        const std::uint32_t pmap = memory.load32(Access::player_mapping_ptr_read, kPlayerMappingPtrAddr);
        abi.prepare_machine_id_copy(pmap, offsetof(PlayerMappingGlobals, machine_ids), kMachineIdCopyDwords, kLocalMachineIdsOff);
        for (std::uint32_t i = 0u; i < kMachineIdCopyDwords; ++i) {
            const std::uint32_t w = memory.load32(Access::copy_machine_ids_read, abi.esi_val());
            memory.store32(Access::copy_machine_ids_write, abi.edi_val(), w);
        }
        const std::uint32_t table = memory.load32(Access::arg_table_init_read, abi.esp_val() + kArgTableStackOff);
        std::uint32_t pass1_byte_ptr = abi.init_pass1(table, kRosterMachineByteOff);
        bool saw_active = false;
        bool allocated_any = false;

        // Pass 1: assign existing machine slots for every active player.
        for (std::uint32_t idx = 0u;;) {
            if (abi.pass1_index_valid(idx, kInvalidSlot32)) {
                const std::uint32_t ptbl = memory.load32(Access::pass1_players_table_read, kPlayersTablePtrAddr);
                const std::uint32_t lim = memory.load32(Access::pass1_max_count_read, ptbl + offsetof(PlayersDatumTable, max_count));
                if (abi.is_signed_lt(idx, lim)) {
                    const std::uint32_t stride = memory.load32(Access::pass1_stride_read, ptbl + offsetof(PlayersDatumTable, element_size));
                    const std::uint32_t data = memory.load32(Access::pass1_data_read, ptbl + offsetof(PlayersDatumTable, data_ptr));
                    const std::uint32_t player = abi.pass1_player_ptr(stride, idx, data);
                    const std::uint16_t salt = memory.load16(Access::pass1_salt_read, player + offsetof(PlayerDatum, salt));
                    if (!abi.is_zero16(salt)) {
                        const std::uint16_t midx = memory.load16(Access::pass1_machine_idx_read, player + offsetof(PlayerDatum, machine_index));
                        if (!abi.is_invalid16(midx, kInvalidMachineIdx)) {
                            const std::uint8_t slot = abi.pass1_find_slot(midx, kLocalMachineIdsOff, kFindMachineSlotTarget);
                            memory.store8(Access::pass1_slot_write, pass1_byte_ptr, slot);
                            saw_active = true;
                        }
                    }
                }
            }
            if (!abi.advance_pass1(idx, pass1_byte_ptr, kRosterEntryStride, kMaxPlayers)) break;
        }

        // Pass 2: for active players still unassigned (0xFF), retry find then allocate.
        std::uint32_t pass2_byte_ptr = abi.init_pass2();
        for (std::uint32_t idx = 0u;;) {
            if (abi.pass2_index_valid(idx, kInvalidSlot32)) {
                const std::uint32_t ptbl = memory.load32(Access::pass2_players_table_read, kPlayersTablePtrAddr);
                const std::uint32_t lim = memory.load32(Access::pass2_max_count_read, ptbl + offsetof(PlayersDatumTable, max_count));
                if (abi.is_signed_lt(idx, lim)) {
                    const std::uint32_t stride = memory.load32(Access::pass2_stride_read, ptbl + offsetof(PlayersDatumTable, element_size));
                    const std::uint32_t data = memory.load32(Access::pass2_data_read, ptbl + offsetof(PlayersDatumTable, data_ptr));
                    const std::uint32_t player = abi.pass2_player_ptr(stride, idx, data);
                    const std::uint16_t salt = memory.load16(Access::pass2_salt_read, player + offsetof(PlayerDatum, salt));
                    if (!abi.is_zero16(salt)) {
                        const std::uint16_t midx = memory.load16(Access::pass2_machine_idx_read, player + offsetof(PlayerDatum, machine_index));
                        if (!abi.is_invalid16(midx, kInvalidMachineIdx)) {
                            const std::uint8_t existing = memory.load8(Access::pass2_existing_slot_read, pass2_byte_ptr);
                            if (abi.is_equal8(existing, kUnassignedSlotByte)) {
                                const std::uint8_t found = abi.pass2_find_slot(midx, kLocalMachineIdsOff, kFindMachineSlotTarget);
                                const bool still_unassigned = abi.is_equal8(found, kUnassignedSlotByte);
                                memory.store8(Access::pass2_find_slot_write, pass2_byte_ptr, found);
                                if (still_unassigned) {
                                    const std::uint16_t midx2 = memory.load16(Access::pass2_alloc_machine_idx_read, player + offsetof(PlayerDatum, machine_index));
                                    const std::uint32_t tbl_arg = memory.load32(Access::pass2_alloc_arg_table_read, abi.esp_val() + kArgTableStackOff);
                                    const std::uint8_t allocated = abi.pass2_allocate_slot(midx2, tbl_arg, kLocalMachineIdsOff, kAllocateMachineSlotTarget);
                                    (void)memory.load32(Access::pass2_alloc_reload_table_read, abi.esp_val() + kArgTableStackOff);
                                    memory.store8(Access::pass2_alloc_slot_write, pass2_byte_ptr, allocated);
                                    allocated_any = true;
                                }
                                saw_active = true;
                            }
                        }
                    }
                }
            }
            if (!abi.advance_pass2(idx, pass2_byte_ptr, kRosterEntryStride, kMaxPlayers)) break;
        }

        abi.finish(kStackFrameSize, kStackPopBytes);
        if (allocated_any) return Outcome::allocated_new_slots;
        return saw_active ? Outcome::assigned_existing_only : Outcome::no_active_players;
    }
};

} // namespace halo2::native_departure_roster_machine_assign
