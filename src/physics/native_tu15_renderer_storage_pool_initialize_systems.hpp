#pragma once
// Native TU1.5 renderer storage pool initializer (1360F0).
// Pure logic: attaches backing buffer and 12-byte limit config to a RendererStoragePool,
// allocates three bucket tables inline (at +0x0C, +0x14, +0x18), optionally allocates a
// fourth bucket table at +0x10 via 165740 when limit[2] != 0, zeroes counters, and
// optionally allocates the 0x9C-byte entry array at +0x2ACC when limit[5] != 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_storage_pool_initialize {

inline constexpr std::uint32_t heap_alloc_target = 0x32a3bbu;
inline constexpr std::uint32_t bucket_table_bytes = 0x18u;
inline constexpr std::uint32_t cdecl_one_arg_bytes = 0x4u;
inline constexpr std::uint32_t cdecl_four_args_bytes = 0x10u;
inline constexpr std::uint32_t tail_entry_stride = 0x9cu;

struct BucketTable {
    std::uint32_t capacity;
    std::uint32_t reserved04;
    std::uint32_t indices_a_ptr;
    std::uint32_t hashes_a_ptr;
    std::uint32_t hashes_b_ptr;
    std::uint32_t indices_b_ptr;
};
static_assert(offsetof(BucketTable, capacity) == 0x0u);
static_assert(offsetof(BucketTable, indices_a_ptr) == 0x8u);
static_assert(offsetof(BucketTable, hashes_a_ptr) == 0xcu);
static_assert(offsetof(BucketTable, hashes_b_ptr) == 0x10u);
static_assert(offsetof(BucketTable, indices_b_ptr) == 0x14u);

struct StorageLimits {
    std::uint32_t d0;
    std::uint32_t d1;
    std::uint32_t d2;
};
static_assert(offsetof(StorageLimits, d0) == 0x0u);
static_assert(offsetof(StorageLimits, d1) == 0x4u);
static_assert(offsetof(StorageLimits, d2) == 0x8u);

struct RendererStoragePool {
    std::uint32_t backing_buffer;
    std::uint8_t pad04[0x8];
    std::uint32_t bucket_table_a;
    std::uint32_t bucket_table_opt;
    std::uint32_t bucket_table_b;
    std::uint32_t bucket_table_c;
    std::uint8_t pad1c[0xa40];
    std::uint16_t count_a;
    std::uint16_t count_b;
    std::uint8_t pad_a60[0x206c];
    std::uint32_t tail_entries_ptr;
    std::uint8_t pad_2ad0[0x4];
    std::uint16_t limit_0;
    std::uint16_t limit_a;
    std::uint16_t limit_opt;
    std::uint16_t limit_b;
    std::uint16_t limit_c;
    std::uint16_t limit_tail;
};
static_assert(offsetof(RendererStoragePool, backing_buffer) == 0x0u);
static_assert(offsetof(RendererStoragePool, bucket_table_a) == 0xcu);
static_assert(offsetof(RendererStoragePool, bucket_table_opt) == 0x10u);
static_assert(offsetof(RendererStoragePool, bucket_table_b) == 0x14u);
static_assert(offsetof(RendererStoragePool, bucket_table_c) == 0x18u);
static_assert(offsetof(RendererStoragePool, count_a) == 0xa5cu);
static_assert(offsetof(RendererStoragePool, count_b) == 0xa5eu);
static_assert(offsetof(RendererStoragePool, tail_entries_ptr) == 0x2accu);
static_assert(offsetof(RendererStoragePool, limit_0) == 0x2ad4u);
static_assert(offsetof(RendererStoragePool, limit_a) == 0x2ad6u);
static_assert(offsetof(RendererStoragePool, limit_opt) == 0x2ad8u);
static_assert(offsetof(RendererStoragePool, limit_b) == 0x2adau);
static_assert(offsetof(RendererStoragePool, limit_c) == 0x2adcu);
static_assert(offsetof(RendererStoragePool, limit_tail) == 0x2adeu);

namespace renderer_storage_pool_initialize {

enum class Access : unsigned {
    backing_buffer_write,
    limits_d0_read,
    limits_d0_write,
    limits_d1_read,
    limits_d1_write,
    limits_d2_read,
    limits_d2_write,
    // Bucket A (inline)
    a_limit_read,
    a_hashes_a_write,
    a_local_word_bytes_write,
    a_indices_a_write,
    a_capacity_write,
    a_local_word_bytes_read,
    a_hashes_b_write,
    a_indices_b_write,
    pool_table_a_write,
    // Bucket B (inline)
    b_limit_read,
    b_hashes_a_write,
    b_local_word_bytes_write,
    b_indices_a_write,
    b_capacity_write,
    b_local_word_bytes_read,
    b_hashes_b_write,
    b_indices_b_write,
    pool_table_b_write,
    // Bucket C (inline)
    c_limit_read,
    c_hashes_a_write,
    c_local_word_bytes_write,
    c_indices_a_write,
    c_capacity_write,
    c_hashes_b_write,
    c_local_word_bytes_read,
    c_indices_b_write,
    // Opt bucket & tail
    opt_limit_test_read,
    pool_table_c_write,
    pool_table_opt_zero_write,
    opt_limit_alloc_read,
    pool_table_opt_write,
    tail_limit_read,
    count_a_zero_write,
    count_b_zero_write,
    tail_ptr_zero_write,
    tail_ptr_write,
};

enum class Outcome : unsigned {
    no_opt_no_tail,
    no_opt_with_tail,
    opt_null_alloc,
    opt_allocated,
    inline_null_alloc,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t pool = frame.pool_ptr();
    const std::uint32_t limits_in = frame.limits_in_ptr();
    const std::uint32_t backing = frame.push_ecx_and_get_backing();
    memory.store32(backing_buffer_write, pool + offsetof(RendererStoragePool, backing_buffer), backing);

    const std::uint32_t d0 = memory.load32(limits_d0_read, limits_in + offsetof(StorageLimits, d0));
    const std::uint32_t limits_out = frame.push_ebp_and_limits_dst(pool);
    memory.store32(limits_d0_write, limits_out + offsetof(StorageLimits, d0), d0);
    const std::uint32_t d1 = memory.load32(limits_d1_read, limits_in + offsetof(StorageLimits, d1));
    frame.push_esi();
    memory.store32(limits_d1_write, limits_out + offsetof(StorageLimits, d1), d1);
    const std::uint32_t d2 = memory.load32(limits_d2_read, limits_in + offsetof(StorageLimits, d2));
    frame.push_edi_and_alloc_size();
    memory.store32(limits_d2_write, limits_out + offsetof(StorageLimits, d2), d2);

    bool any_inline_null = false;

    // Bucket A
    std::uint32_t table_a = frame.alloc_struct_a(heap_alloc_target);
    if (frame.is_nonzero_esi(table_a)) {
        const std::uint16_t raw = memory.load16(a_limit_read, pool + offsetof(RendererStoragePool, limit_a));
        const std::uint32_t cap = frame.setup_inline_a(raw);
        const std::uint32_t ha = frame.call_a_hashes_a(heap_alloc_target);
        memory.store32(a_hashes_a_write, table_a + offsetof(BucketTable, hashes_a_ptr), ha);
        const std::uint32_t wb = frame.push_a_word_bytes();
        memory.store32(a_local_word_bytes_write, frame.esp_off(0x14u), wb);
        const std::uint32_t ia = frame.call_a_indices_a(heap_alloc_target);
        frame.push_a_dword_bytes();
        memory.store32(a_indices_a_write, table_a + offsetof(BucketTable, indices_a_ptr), ia);
        memory.store32(a_capacity_write, table_a + offsetof(BucketTable, capacity), cap);
        const std::uint32_t hb = frame.call_a_hashes_b(heap_alloc_target);
        const std::uint32_t wb2 = memory.load32(a_local_word_bytes_read, frame.esp_off(0x18u));
        frame.push_a_wb2(wb2);
        memory.store32(a_hashes_b_write, table_a + offsetof(BucketTable, hashes_b_ptr), hb);
        const std::uint32_t ib = frame.call_a_indices_b(heap_alloc_target);
        memory.store32(a_indices_b_write, table_a + offsetof(BucketTable, indices_b_ptr), ib);
    } else {
        table_a = frame.zero_esi();
        any_inline_null = true;
    }
    frame.push_b_struct_size();
    memory.store32(pool_table_a_write, pool + offsetof(RendererStoragePool, bucket_table_a), table_a);

    // Bucket B
    std::uint32_t table_b = frame.alloc_struct_b(heap_alloc_target);
    if (frame.is_nonzero_esi(table_b)) {
        const std::uint16_t raw = memory.load16(b_limit_read, pool + offsetof(RendererStoragePool, limit_b));
        const std::uint32_t cap = frame.setup_inline_b(raw);
        const std::uint32_t ha = frame.call_b_hashes_a(heap_alloc_target);
        memory.store32(b_hashes_a_write, table_b + offsetof(BucketTable, hashes_a_ptr), ha);
        const std::uint32_t wb = frame.push_b_word_bytes();
        memory.store32(b_local_word_bytes_write, frame.esp_off(0x14u), wb);
        const std::uint32_t ia = frame.call_b_indices_a(heap_alloc_target);
        frame.push_b_dword_bytes();
        memory.store32(b_indices_a_write, table_b + offsetof(BucketTable, indices_a_ptr), ia);
        memory.store32(b_capacity_write, table_b + offsetof(BucketTable, capacity), cap);
        const std::uint32_t hb = frame.call_b_hashes_b(heap_alloc_target);
        const std::uint32_t wb2 = memory.load32(b_local_word_bytes_read, frame.esp_off(0x18u));
        frame.push_b_wb2(wb2);
        memory.store32(b_hashes_b_write, table_b + offsetof(BucketTable, hashes_b_ptr), hb);
        const std::uint32_t ib = frame.call_b_indices_b(heap_alloc_target);
        memory.store32(b_indices_b_write, table_b + offsetof(BucketTable, indices_b_ptr), ib);
    } else {
        table_b = frame.zero_esi();
        any_inline_null = true;
    }
    frame.push_c_struct_size();
    memory.store32(pool_table_b_write, pool + offsetof(RendererStoragePool, bucket_table_b), table_b);

    // Bucket C (note: stores hashes_b before loading local word_bytes!)
    std::uint32_t table_c = frame.alloc_struct_c(heap_alloc_target);
    if (frame.is_nonzero_esi(table_c)) {
        const std::uint16_t raw = memory.load16(c_limit_read, pool + offsetof(RendererStoragePool, limit_c));
        const std::uint32_t cap = frame.setup_inline_c(raw);
        const std::uint32_t ha = frame.call_c_hashes_a(heap_alloc_target);
        memory.store32(c_hashes_a_write, table_c + offsetof(BucketTable, hashes_a_ptr), ha);
        const std::uint32_t wb = frame.push_c_word_bytes();
        memory.store32(c_local_word_bytes_write, frame.esp_off(0x14u), wb);
        const std::uint32_t ia = frame.call_c_indices_a(heap_alloc_target);
        frame.push_c_dword_bytes();
        memory.store32(c_indices_a_write, table_c + offsetof(BucketTable, indices_a_ptr), ia);
        memory.store32(c_capacity_write, table_c + offsetof(BucketTable, capacity), cap);
        const std::uint32_t hb = frame.call_c_hashes_b(heap_alloc_target);
        memory.store32(c_hashes_b_write, table_c + offsetof(BucketTable, hashes_b_ptr), hb);
        const std::uint32_t wb2 = memory.load32(c_local_word_bytes_read, frame.esp_off(0x18u));
        frame.push_c_wb2(wb2);
        const std::uint32_t ib = frame.call_c_indices_b(heap_alloc_target);
        memory.store32(c_indices_b_write, table_c + offsetof(BucketTable, indices_b_ptr), ib);
    } else {
        table_c = frame.zero_esi();
        any_inline_null = true;
    }

    // Optional bucket table via direct call to 165740
    frame.zero_ebp();
    const std::uint16_t opt_lim = memory.load16(opt_limit_test_read, pool + offsetof(RendererStoragePool, limit_opt));
    const bool has_opt = frame.is_nonzero_u16_vs_ebp(opt_lim);
    memory.store32(pool_table_c_write, pool + offsetof(RendererStoragePool, bucket_table_c), table_c);
    memory.store32(pool_table_opt_zero_write, pool + offsetof(RendererStoragePool, bucket_table_opt), 0u);

    bool opt_was_null = false;
    bool opt_was_alloc = false;
    if (has_opt) {
        std::uint32_t opt_tbl = frame.alloc_struct_opt(heap_alloc_target);
        if (frame.is_nonzero_u32_vs_ebp(opt_tbl)) {
            const std::uint16_t opt_raw = memory.load16(opt_limit_alloc_read, pool + offsetof(RendererStoragePool, limit_opt));
            opt_tbl = frame.init_opt_table(opt_raw, opt_tbl);
            opt_was_alloc = true;
        } else {
            opt_tbl = frame.zero_eax();
            opt_was_null = true;
        }
        memory.store32(pool_table_opt_write, pool + offsetof(RendererStoragePool, bucket_table_opt), opt_tbl);
    }

    // Tail entry array
    const std::uint16_t tail_lim = memory.load16(tail_limit_read, pool + offsetof(RendererStoragePool, limit_tail));
    frame.pop_edi_esi();
    memory.store16(count_a_zero_write, pool + offsetof(RendererStoragePool, count_a), 0u);
    memory.store16(count_b_zero_write, pool + offsetof(RendererStoragePool, count_b), 0u);
    memory.store32(tail_ptr_zero_write, pool + offsetof(RendererStoragePool, tail_entries_ptr), 0u);
    const bool has_tail = frame.check_tail_limit_and_pop_ebp(tail_lim);
    if (has_tail) {
        const std::uint32_t tail_ptr = frame.alloc_tail_entries(tail_lim, heap_alloc_target);
        memory.store32(tail_ptr_write, pool + offsetof(RendererStoragePool, tail_entries_ptr), tail_ptr);
    }
    frame.finish();

    if (any_inline_null) return Outcome::inline_null_alloc;
    if (opt_was_null) return Outcome::opt_null_alloc;
    if (opt_was_alloc) return Outcome::opt_allocated;
    return has_tail ? Outcome::no_opt_with_tail : Outcome::no_opt_no_tail;
}

} // namespace renderer_storage_pool_initialize
} // namespace halo2::native_renderer_storage_pool_initialize
