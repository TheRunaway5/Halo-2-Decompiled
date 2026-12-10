#pragma once
// Native TU1.5 resource cache entry eviction callback (126400).
// Waits until an allocated resource cache slot is ready (flushing via 0x1236A0
// and yielding via 0x2DBF74 if needed), marks slot+0x08 = -1, clears the owner
// back-pointer at [slot+0x0C]+0x0C = -1, and deletes the datum via 0x16E8A0 (RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_resource_cache_evict {

inline constexpr std::uint32_t cache_array_global = 0x4f0418u;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t entry_stride_shift = 4u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t flush_flags_arg = 8u;

inline constexpr std::uint32_t flush_io_target = 0x1236a0u;
inline constexpr std::uint32_t yield_spin_target = 0x2dbf74u;
inline constexpr std::uint32_t datum_delete_target = 0x16e8a0u;

struct ResourceCacheSlotLayout {
    std::uint32_t header;     // +0x00
    std::uint8_t ready_flag;  // +0x04
    std::byte pad_05[3];
    std::uint32_t state_word; // +0x08
    std::uint32_t owner_ptr;  // +0x0c
};
static_assert(offsetof(ResourceCacheSlotLayout, ready_flag) == 0x4u);
static_assert(offsetof(ResourceCacheSlotLayout, state_word) == 0x8u);
static_assert(offsetof(ResourceCacheSlotLayout, owner_ptr) == 0xcu);

struct ResourceOwnerRecordLayout {
    std::byte pad_00[0xc];
    std::uint32_t cache_datum; // +0x0c
};
static_assert(offsetof(ResourceOwnerRecordLayout, cache_datum) == 0xcu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct resource_cache_evict {
    enum class Access : unsigned {
        cache_array_ptr,
        cache_data_ptr,
        datum_arg,
        entry_state_read,
        entry_ready_check0,
        entry_ready_check1,
        entry_ready_check2,
        entry_ready_spin,
        entry_state_clear,
        entry_owner_read,
        cache_array_reload,
        owner_slot_clear,
    };

    enum class Outcome : unsigned {
        already_unallocated,
        ready_immediately,
        ready_after_flush,
        ready_after_recheck,
        ready_after_spin,
    };

    struct Kept {
        std::uint32_t datum;
        std::uint32_t entry;
    };

    template<class Memory, class Frame>
    static Outcome evict(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t array_ptr = memory.load32(cache_array_ptr, cache_array_global);
        const std::uint32_t data_base = memory.load32(cache_data_ptr, at(array_ptr, array_data_offset));
        frame.push_ebx();
        const std::uint32_t datum = memory.load32(datum_arg, frame.datum_arg_addr());
        const std::uint32_t slot_off = frame.save_regs_and_slot_offset(datum);
        const std::uint32_t state =
            memory.load32(entry_state_read, at(data_base + slot_off, offsetof(ResourceCacheSlotLayout, state_word)));
        Kept kept{datum, frame.add_entry_base(slot_off, data_base)};

        Outcome outcome = Outcome::already_unallocated;
        if (!frame.is_invalid_state(state)) {
            const std::uint32_t r0 =
                memory.load8(entry_ready_check0, at(kept.entry, offsetof(ResourceCacheSlotLayout, ready_flag)));
            if (frame.test_byte_nonzero(r0)) {
                outcome = Outcome::ready_immediately;
            } else {
                frame.call_flush_io(kept);
                const std::uint32_t r1 =
                    memory.load8(entry_ready_check1, at(kept.entry, offsetof(ResourceCacheSlotLayout, ready_flag)));
                if (frame.test_byte_nonzero(r1)) {
                    outcome = Outcome::ready_after_flush;
                } else {
                    const std::uint32_t r2 =
                        memory.load8(entry_ready_check2, at(kept.entry, offsetof(ResourceCacheSlotLayout, ready_flag)));
                    if (frame.test_byte_nonzero(r2)) {
                        outcome = Outcome::ready_after_recheck;
                    } else {
                        outcome = Outcome::ready_after_spin;
                        for (;;) {
                            frame.call_yield_spin(kept);
                            const std::uint32_t rs = memory.load8(
                                entry_ready_spin, at(kept.entry, offsetof(ResourceCacheSlotLayout, ready_flag)));
                            if (frame.test_byte_nonzero(rs)) break;
                        }
                    }
                }
            }
            memory.store32(entry_state_clear, at(kept.entry, offsetof(ResourceCacheSlotLayout, state_word)),
                           invalid_handle);
        }

        const std::uint32_t owner_ptr =
            memory.load32(entry_owner_read, at(kept.entry, offsetof(ResourceCacheSlotLayout, owner_ptr)));
        (void)memory.load32(cache_array_reload, cache_array_global);
        frame.prepare_delete_eax(kept.datum);
        memory.store32(owner_slot_clear, at(owner_ptr, offsetof(ResourceOwnerRecordLayout, cache_datum)),
                       invalid_handle);
        frame.call_datum_delete();
        frame.close_frame();
        return outcome;
    }
};

} // namespace halo2::native_resource_cache_evict
