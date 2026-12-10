#pragma once
// Native TU1.5 hash table storage allocator (140C80).
// Allocates a hash table buffer of size 0x3C + buckets*4 + (elem_size+0xC)*max_count
// via allocator vtable slot 0, copies the 32-byte name via direct run_32a4e0
// (cdecl), populates header fields (+0x1F..+0x34), and initializes free chains
// via direct run_140cf0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_hash_table_alloc {

inline constexpr std::uint32_t entry_header_overhead = 0x0cu;
inline constexpr std::uint32_t table_header_bytes = 0x3cu;
inline constexpr std::uint32_t name_copy_limit = 0x20u;
inline constexpr std::uint32_t cdecl_cleanup_bytes = 0x0cu;
inline constexpr std::uint32_t stack_cleanup_bytes = 20u;
inline constexpr std::uint32_t strncpy_target = 0x32a4e0u;
inline constexpr std::uint32_t table_reset_target = 0x140cf0u;

struct HashTableHeaderLayout {
    char name[0x20u];           // +0x00..+0x1f
    std::uint32_t bucket_count; // +0x20
    std::uint32_t max_count;    // +0x24
    std::uint32_t element_size; // +0x28
    std::uint32_t hash_fn;      // +0x2c
    std::uint32_t compare_fn;   // +0x30
    std::uint32_t allocator;    // +0x34
};
static_assert(offsetof(HashTableHeaderLayout, bucket_count) == 0x20u);
static_assert(offsetof(HashTableHeaderLayout, max_count) == 0x24u);
static_assert(offsetof(HashTableHeaderLayout, element_size) == 0x28u);
static_assert(offsetof(HashTableHeaderLayout, hash_fn) == 0x2cu);
static_assert(offsetof(HashTableHeaderLayout, compare_fn) == 0x30u);
static_assert(offsetof(HashTableHeaderLayout, allocator) == 0x34u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct hash_table_alloc {
    enum class Access : unsigned {
        elem_size_arg,
        vtable_ptr_read,
        buckets_arg_read,
        alloc_fn_read,
        name_arg_read,
        compare_fn_arg,
        hash_fn_arg,
        elem_size_reload,
        compare_fn_write,
        name_nul_write,
        buckets_write,
        max_count_write,
        hash_fn_write,
        allocator_write,
        elem_size_write,
    };

    enum class Outcome : unsigned {
        alloc_failed,
        allocated,
    };

    struct Kept {
        std::uint32_t ebx_val;
        std::uint32_t ebp_val;
        std::uint32_t esi_val;
        std::uint32_t edi_val;
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t max_count, std::uint32_t allocator) {
        using enum Access;

        const std::uint32_t elem_sz = memory.load32(elem_size_arg, frame.esp_offset(0x8u));
        const std::uint32_t vtable = memory.load32(vtable_ptr_read, allocator);
        const std::uint32_t entries_bytes = frame.compute_entries_bytes(elem_sz, max_count);
        frame.push_ebp();
        const std::uint32_t buckets = memory.load32(buckets_arg_read, frame.esp_offset(0x10u));
        const std::uint32_t total_bytes = frame.compute_total_and_push(entries_bytes, buckets, allocator);
        (void)total_bytes;

        const std::uint32_t alloc_fn = memory.load32(alloc_fn_read, vtable);
        Kept kept{max_count, buckets, 0u, allocator};
        const std::uint32_t table = frame.call_vtable_alloc(alloc_fn, kept);
        if (!frame.test_nonzero(table)) {
            frame.epilogue(table);
            return Outcome::alloc_failed;
        }

        const std::uint32_t name_ptr = memory.load32(name_arg_read, frame.esp_offset(0x0cu));
        frame.call_strncpy(table, name_ptr, kept);

        const std::uint32_t cmp_fn = memory.load32(compare_fn_arg, frame.esp_offset(0x28u));
        const std::uint32_t h_fn = memory.load32(hash_fn_arg, frame.esp_offset(0x24u));
        const std::uint32_t esz = memory.load32(elem_size_reload, frame.esp_offset(0x1cu));
        memory.store32(compare_fn_write, at(kept.esi_val, offsetof(HashTableHeaderLayout, compare_fn)), cmp_fn);
        frame.cleanup_cdecl_and_set_edx(kept.esi_val);
        memory.store8(name_nul_write, at(kept.esi_val, 0x1fu), 0u);
        memory.store32(buckets_write, at(kept.esi_val, offsetof(HashTableHeaderLayout, bucket_count)), kept.ebp_val);
        memory.store32(max_count_write, at(kept.esi_val, offsetof(HashTableHeaderLayout, max_count)), kept.ebx_val);
        memory.store32(hash_fn_write, at(kept.esi_val, offsetof(HashTableHeaderLayout, hash_fn)), h_fn);
        memory.store32(allocator_write, at(kept.esi_val, offsetof(HashTableHeaderLayout, allocator)), kept.edi_val);
        memory.store32(elem_size_write, at(kept.esi_val, offsetof(HashTableHeaderLayout, element_size)), esz);

        frame.call_table_reset(kept);
        frame.epilogue(kept.esi_val);
        return Outcome::allocated;
    }
};

} // namespace halo2::native_hash_table_alloc
