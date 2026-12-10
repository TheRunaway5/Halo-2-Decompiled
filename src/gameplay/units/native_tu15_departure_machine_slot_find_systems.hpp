#pragma once
// Native TU1.5 departure machine slot lookup (19DC50).
// Searches the 16-entry machine table at departure_table + 0xDC24 (stride 0x0B)
// for a used slot whose 6-byte machine ID matches the stack argument pointer,
// returning its slot index (0..15) or -1 if absent.
#include <cstddef>
#include <cstdint>

namespace halo2::native_departure_machine_slot_find {

inline constexpr std::uint32_t kMachineTableOffset = 0xdc24u;
inline constexpr std::uint32_t kMachineSlotStride = 0xbu;
inline constexpr std::uint32_t kMachineUsedFieldOffset = 0x6u;
inline constexpr std::uint32_t kMachineIdWordCount = 0x3u;
inline constexpr std::uint32_t kMaxMachineSlots = 0x10u;
inline constexpr std::uint32_t kInvalidSlot = 0xffffffffu;
inline constexpr std::uint32_t kArgStackOffset = 0x14u;
inline constexpr std::uint32_t kStackPopBytes = 4u;

struct DepartureMachineSlot {
    std::byte machine_id_words[kMachineIdWordCount * 2u];
    std::uint8_t used;
    std::uint8_t pad[4];
};
static_assert(offsetof(DepartureMachineSlot, machine_id_words) == 0x0u);
static_assert(offsetof(DepartureMachineSlot, used) == kMachineUsedFieldOffset);
static_assert(sizeof(DepartureMachineSlot) == kMachineSlotStride);

struct departure_machine_slot_find {
    enum class Access : unsigned {
        slot_used_read,
        arg_id_ptr_read,
        cmp_slot_word_read,
        cmp_arg_word_read,
    };

    enum class Outcome : unsigned {
        not_found,
        found_slot,
        found_last_slot,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        std::uint32_t slot_ptr = abi.prologue_and_init_table(kMachineTableOffset);
        std::uint32_t found_idx = kInvalidSlot;
        for (;;) {
            if (!abi.is_still_searching(kInvalidSlot)) {
                abi.finish(kStackPopBytes);
                return Outcome::found_slot;
            }
            const std::uint8_t used = memory.load8(Access::slot_used_read, slot_ptr + offsetof(DepartureMachineSlot, used));
            if (abi.is_nonzero8(used)) {
                const std::uint32_t arg_ptr = memory.load32(Access::arg_id_ptr_read, abi.esp_val() + kArgStackOffset);
                abi.prepare_word_compare(slot_ptr, arg_ptr, kMachineIdWordCount);
                for (std::uint32_t w = 0u; w < kMachineIdWordCount; ++w) {
                    // The retained translated route evaluates EDI's word before ESI's; match its read trace order.
                    const std::uint16_t rhs = memory.load16(Access::cmp_arg_word_read, abi.edi_val());
                    const std::uint16_t lhs = memory.load16(Access::cmp_slot_word_read, abi.esi_val());
                    if (!abi.step_word_compare(lhs, rhs)) break;
                }
                if (abi.last_compare_equal()) {
                    found_idx = abi.record_match();
                }
            }
            if (!abi.advance_slot(slot_ptr, kMachineSlotStride, kMaxMachineSlots)) {
                abi.finish(kStackPopBytes);
                return (found_idx != kInvalidSlot) ? Outcome::found_last_slot : Outcome::not_found;
            }
        }
    }
};

} // namespace halo2::native_departure_machine_slot_find
