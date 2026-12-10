#pragma once
// Native TU1.5 departure machine slot allocator (19DBF0).
// Scans the 16-entry machine table at departure_table + 0xDC24 (stride 0x0B)
// for the first unused slot (used flag at +0x06 == 0), zero-initializes it,
// marks it used, copies the 6-byte machine ID from EDI, and returns the slot
// index (or -1 if all 16 slots are occupied).
#include <cstddef>
#include <cstdint>

namespace halo2::native_departure_machine_slot_allocate {

inline constexpr std::uint32_t kMachineTableOffset = 0xdc24u;
inline constexpr std::uint32_t kMachineSlotStride = 0xbu;
inline constexpr std::uint32_t kMachineUsedFieldOffset = 0x6u;
inline constexpr std::uint32_t kMachineTableUsedStart = kMachineTableOffset + kMachineUsedFieldOffset; // 0xdc2a
inline constexpr std::uint32_t kMaxMachineSlots = 0x10u;
inline constexpr std::uint32_t kInvalidSlot = 0xffffffffu;

struct DepartureMachineSlot {
    std::byte machine_id_lo[4];
    std::byte machine_id_hi[2];
    std::uint8_t used;
    std::uint8_t pad[4];
};
static_assert(offsetof(DepartureMachineSlot, machine_id_lo) == 0x0u);
static_assert(offsetof(DepartureMachineSlot, machine_id_hi) == 0x4u);
static_assert(offsetof(DepartureMachineSlot, used) == kMachineUsedFieldOffset);
static_assert(sizeof(DepartureMachineSlot) == kMachineSlotStride);

struct departure_machine_slot_allocate {
    enum class Access : unsigned {
        slot_used_read,
        slot_zero_0_write,
        slot_zero_4_write,
        slot_zero_8_write,
        slot_zero_10_write,
        slot_used_write,
        src_id_lo_read,
        dst_id_lo_write,
        src_id_hi_read,
        dst_id_hi_write,
    };

    enum class Outcome : unsigned {
        table_full,
        allocated_slot,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        std::uint32_t used_ptr = abi.prologue_and_init_scan(kMachineTableUsedStart);
        std::uint32_t slot = 0u;
        for (;;) {
            const std::uint8_t used = memory.load8(Access::slot_used_read, used_ptr);
            if (abi.is_zero8(used)) break;
            if (!abi.advance_scan(slot, used_ptr, kMachineSlotStride, kMaxMachineSlots)) {
                abi.finish_full();
                return Outcome::table_full;
            }
        }
        if (abi.is_invalid_slot(slot, kInvalidSlot)) {
            abi.finish_allocated();
            return Outcome::table_full;
        }
        const std::uint32_t slot_ptr = abi.prepare_slot_zero(slot, kMachineSlotStride, kMachineTableOffset);
        memory.store32(Access::slot_zero_0_write, slot_ptr + 0x0u, 0u);
        memory.store32(Access::slot_zero_4_write, slot_ptr + 0x4u, 0u);
        memory.store16(Access::slot_zero_8_write, slot_ptr + 0x8u, 0u);
        memory.store8(Access::slot_zero_10_write, slot_ptr + 0xau, 0u);
        memory.store8(Access::slot_used_write, slot_ptr + kMachineUsedFieldOffset, 1u);
        const std::uint32_t src = abi.edi_val();
        const std::uint32_t id_lo = memory.load32(Access::src_id_lo_read, src + 0x0u);
        memory.store32(Access::dst_id_lo_write, slot_ptr + offsetof(DepartureMachineSlot, machine_id_lo), id_lo);
        const std::uint16_t id_hi = memory.load16(Access::src_id_hi_read, src + 0x4u);
        memory.store16(Access::dst_id_hi_write, slot_ptr + offsetof(DepartureMachineSlot, machine_id_hi), id_hi);
        abi.finish_allocated();
        return Outcome::allocated_slot;
    }
};

} // namespace halo2::native_departure_machine_slot_allocate
