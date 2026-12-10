#pragma once
// Native TU1.5 cache table age rebase on clock wrap (13FD10).
// Pure logic: resets cache_ctx->clock (+0x38) to 0x101 and iterates active
// entries in cache_ctx->datum_table (+0x64), clamping each entry's last-used
// timestamp (+0x14) into [0, 0x100] relative to 0x7FFFFFFF.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cache_table_rebase_ages {

inline constexpr std::uint32_t rebased_clock_value = 0x101u;
inline constexpr std::uint32_t clock_wrap_max = 0x7fffffffu;
inline constexpr std::uint32_t rebase_window = 0x100u;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;

struct CacheContext {
    std::uint8_t reserved0[0x38];
    std::uint32_t frame_clock;
    std::uint8_t reserved1[0x28];
    std::uint32_t datum_table_ptr;
};
static_assert(offsetof(CacheContext, frame_clock) == 0x38u);
static_assert(offsetof(CacheContext, datum_table_ptr) == 0x64u);

struct DatumTable {
    std::uint8_t reserved0[0x24];
    std::uint32_t element_size;
    std::uint8_t reserved1[0x10];
    std::uint32_t first_unused;
    std::uint8_t reserved2[0x8];
    std::uint32_t data_ptr;
    std::uint32_t active_bitset_ptr;
};
static_assert(offsetof(DatumTable, element_size) == 0x24u);
static_assert(offsetof(DatumTable, first_unused) == 0x38u);
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);
static_assert(offsetof(DatumTable, active_bitset_ptr) == 0x48u);

struct CacheEntry {
    std::uint8_t reserved[0x14];
    std::uint32_t last_used_frame;
};
static_assert(offsetof(CacheEntry, last_used_frame) == 0x14u);

namespace cache_table_rebase_ages {

enum class Access : unsigned {
    datum_table_read,
    clock_reset_write,
    first_unused_read,
    bitset_ptr_read,
    bitset_word_read,
    element_size_read,
    data_ptr_read,
    entry_age_read,
    entry_age_zero_write,
    entry_age_rebase_write,
};

enum class Outcome : unsigned {
    empty_table,
    rebased_zero_only,
    rebased_recent,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t ctx = frame.prologue();
    const std::uint32_t tbl = memory.load32(datum_table_read, ctx + offsetof(CacheContext, datum_table_ptr));
    memory.store32(clock_reset_write, ctx + offsetof(CacheContext, frame_clock), rebased_clock_value);
    frame.init_index_invalid();

    bool any_entry = false;
    bool any_recent = false;
    for (;;) {
        if (!frame.inc_index_nonneg()) break;
        const std::uint32_t limit = memory.load32(first_unused_read, tbl + offsetof(DatumTable, first_unused));
        if (!frame.index_lt_limit(limit)) break;
        const std::uint32_t bits = memory.load32(bitset_ptr_read, tbl + offsetof(DatumTable, active_bitset_ptr));
        bool found = false;
        for (;;) {
            const std::uint32_t word_addr = frame.prep_bitset_probe(bits);
            const std::uint32_t word = memory.load32(bitset_word_read, word_addr);
            if (frame.is_bit_set(word)) {
                found = true;
                break;
            }
            if (!frame.advance_bitset_scan(limit)) break;
        }
        if (!found) break;
        if (frame.is_index_invalid(invalid_index)) break;

        const std::uint32_t esize = memory.load32(element_size_read, tbl + offsetof(DatumTable, element_size));
        const std::uint32_t dptr = memory.load32(data_ptr_read, tbl + offsetof(DatumTable, data_ptr));
        const auto [entry, nonzero] = frame.compute_entry_ptr(esize, dptr);
        if (!nonzero) break;
        any_entry = true;
        const std::uint32_t age = memory.load32(entry_age_read, entry + offsetof(CacheEntry, last_used_frame));
        const auto [expired, rebased] = frame.rebase_age(age, clock_wrap_max, rebase_window);
        if (expired) {
            memory.store32(entry_age_zero_write, entry + offsetof(CacheEntry, last_used_frame), 0u);
        } else {
            any_recent = true;
            memory.store32(entry_age_rebase_write, entry + offsetof(CacheEntry, last_used_frame), rebased);
        }
    }

    frame.finish();
    if (!any_entry) return Outcome::empty_table;
    return any_recent ? Outcome::rebased_recent : Outcome::rebased_zero_only;
}

} // namespace cache_table_rebase_ages
} // namespace halo2::native_cache_table_rebase_ages
