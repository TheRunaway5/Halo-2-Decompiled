#pragma once
// Native TU1.5 resource cache entry evictability check (1263C0).
// Looks up a datum in the resource cache datum array [0x4F0418] (stride 16)
// and returns true in AL iff slot+0x08 != -1 and busy byte slot+0x04 == 0 (RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_resource_cache_evictable {

inline constexpr std::uint32_t cache_array_global = 0x4f0418u;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t entry_stride_shift = 4u;
inline constexpr std::uint32_t invalid_state = 0xffffffffu;

struct ResourceCacheEntryLayout {
    std::uint32_t header;     // +0x00
    std::uint8_t busy_flag;   // +0x04
    std::byte pad_05[3];
    std::uint32_t state_word; // +0x08
    std::uint32_t owner_ptr;  // +0x0c
};
static_assert(offsetof(ResourceCacheEntryLayout, busy_flag) == 0x4u);
static_assert(offsetof(ResourceCacheEntryLayout, state_word) == 0x8u);
static_assert(offsetof(ResourceCacheEntryLayout, owner_ptr) == 0xcu);
static_assert(sizeof(ResourceCacheEntryLayout) == (1u << entry_stride_shift));

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct resource_cache_evictable {
    enum class Access : unsigned {
        datum_arg,
        cache_array_ptr,
        cache_data_ptr,
        entry_state_word,
        entry_busy_byte,
    };

    enum class Outcome : unsigned {
        slot_unallocated,
        slot_busy,
        evictable,
    };

    template<class Memory, class Frame>
    static Outcome check(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t datum = memory.load32(datum_arg, frame.datum_arg_addr());
        const std::uint32_t array_ptr = memory.load32(cache_array_ptr, cache_array_global);
        const std::uint32_t slot_idx = frame.mask_slot_and_save_esi(datum);
        const std::uint32_t data_base = memory.load32(cache_data_ptr, at(array_ptr, array_data_offset));
        const std::uint32_t slot_off = frame.shift_slot_offset(slot_idx);
        const std::uint32_t state =
            memory.load32(entry_state_word, at(data_base + slot_off, offsetof(ResourceCacheEntryLayout, state_word)));
        const std::uint32_t entry = frame.add_entry_base(slot_off, data_base);

        if (frame.clear_al_and_is_unallocated(state)) {
            frame.return_result();
            return Outcome::slot_unallocated;
        }
        const std::uint32_t busy =
            memory.load8(entry_busy_byte, at(entry, offsetof(ResourceCacheEntryLayout, busy_flag)));
        if (frame.test_busy_nonzero(busy)) {
            frame.return_result();
            return Outcome::slot_busy;
        }
        frame.set_al_one();
        frame.return_result();
        return Outcome::evictable;
    }
};

} // namespace halo2::native_resource_cache_evictable
