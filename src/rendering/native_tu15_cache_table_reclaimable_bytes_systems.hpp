#pragma once
// Native TU1.5 cache table reclaimable bytes sum (140430).
// Pure logic: sums byte sizes (+4) of active entries in cache_ctx->datum_table
// (+0x64) that are either outside the recent age window (`age + window >= clock`)
// or accepted by the optional indirect filter callback (`cache_ctx + 0x24`).
#include <cstddef>
#include <cstdint>

namespace halo2::native_cache_table_reclaimable_bytes {

inline constexpr std::uint32_t invalid_index = 0xffffffffu;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

struct CacheContext {
    std::uint8_t reserved0[0x24];
    std::uint32_t filter_fn_ptr;
    std::uint8_t reserved1[0x10];
    std::uint32_t frame_clock;
    std::uint8_t reserved2[0x28];
    std::uint32_t datum_table_ptr;
};
static_assert(offsetof(CacheContext, filter_fn_ptr) == 0x24u);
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
    std::int16_t salt;
    std::uint16_t flags;
    std::uint32_t byte_size;
    std::uint8_t reserved[0xc];
    std::uint32_t last_used_frame;
};
static_assert(offsetof(CacheEntry, salt) == 0x0u);
static_assert(offsetof(CacheEntry, byte_size) == 0x4u);
static_assert(offsetof(CacheEntry, last_used_frame) == 0x14u);

namespace cache_table_reclaimable_bytes {

enum class Access : unsigned {
    arg_ctx_read,
    datum_table_read,
    acc_zero_write,
    first_unused_read,
    bitset_ptr_read,
    bitset_word_read,
    element_size_read,
    data_ptr_read,
    entry_salt_read,
    entry_age_read,
    arg_window_read,
    ctx_clock_read,
    ctx_filter_fn_read,
    acc_reload_read,
    entry_size_read,
    acc_update_write,
    acc_final_read,
};

enum class Outcome : unsigned {
    empty_table,
    summed_without_filter,
    filtered_by_callback,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebx_ebp();
    const std::uint32_t ctx = memory.load32(arg_ctx_read, frame.esp_off(0xcu));
    frame.push_esi_edi();
    const std::uint32_t tbl = memory.load32(datum_table_read, ctx + offsetof(CacheContext, datum_table_ptr));
    memory.store32(acc_zero_write, frame.esp_off(0x14u), 0u);
    frame.init_prev_invalid();

    bool any_entry = false;
    bool used_filter = false;
    for (;;) {
        if (!frame.step_index_nonneg()) break;
        const std::uint32_t limit = memory.load32(first_unused_read, tbl + offsetof(DatumTable, first_unused));
        if (!frame.index_lt_limit(limit)) break;
        const std::uint32_t bits = memory.load32(bitset_ptr_read, tbl + offsetof(DatumTable, active_bitset_ptr));
        bool found = false;
        for (;;) {
            const std::uint32_t waddr = frame.prep_bitset_probe(bits);
            const std::uint32_t word = memory.load32(bitset_word_read, waddr);
            if (frame.is_bit_set(word)) {
                found = true;
                break;
            }
            if (!frame.advance_bitset_scan(limit)) break;
        }
        if (!found) break;
        if (frame.is_index_invalid(invalid_index)) break;

        any_entry = true;
        const std::uint32_t esize = memory.load32(element_size_read, tbl + offsetof(DatumTable, element_size));
        const std::uint32_t dptr = memory.load32(data_ptr_read, tbl + offsetof(DatumTable, data_ptr));
        const std::uint32_t off = frame.mul_entry_offset(esize);
        const std::uint16_t salt = memory.load16(entry_salt_read, dptr + off + offsetof(CacheEntry, salt));
        const std::uint32_t age = memory.load32(entry_age_read, dptr + off + offsetof(CacheEntry, last_used_frame));
        const std::uint32_t entry = frame.build_handle_and_entry(off, dptr, salt);
        const std::uint32_t win = memory.load32(arg_window_read, frame.esp_off(0x18u));
        const std::uint32_t sum_age = frame.add_window(age, win);
        const std::uint32_t clk = memory.load32(ctx_clock_read, ctx + offsetof(CacheContext, frame_clock));
        bool include_entry = true;
        if (frame.is_recent_age(sum_age, clk)) {
            const std::uint32_t fn = memory.load32(ctx_filter_fn_read, ctx + offsetof(CacheContext, filter_fn_ptr));
            if (!frame.is_fn_nonzero(fn)) {
                include_entry = false;
            } else {
                used_filter = true;
                include_entry = frame.call_filter_callback(fn);
            }
        }
        if (include_entry) {
            const std::uint32_t cur_acc = memory.load32(acc_reload_read, frame.esp_off(0x14u));
            const std::uint32_t bsz = memory.load32(entry_size_read, entry + offsetof(CacheEntry, byte_size));
            const std::uint32_t next_acc = frame.add_acc(cur_acc, bsz);
            memory.store32(acc_update_write, frame.esp_off(0x14u), next_acc);
        }
    }

    const std::uint32_t total = memory.load32(acc_final_read, frame.esp_off(0x14u));
    frame.finish(total, ret_pop_bytes);
    if (!any_entry) return Outcome::empty_table;
    return used_filter ? Outcome::filtered_by_callback : Outcome::summed_without_filter;
}

} // namespace cache_table_reclaimable_bytes
} // namespace halo2::native_cache_table_reclaimable_bytes
