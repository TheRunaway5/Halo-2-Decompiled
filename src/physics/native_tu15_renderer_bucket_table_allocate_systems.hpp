#pragma once
// Native TU1.5 renderer bucket table allocator (165740).
// Pure logic: allocates four parallel arrays (two 4-byte-element and two 2-byte-element
// buffers sized by `capacity`) via 0x32684B and initializes a RendererBucketTable struct.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_bucket_table_allocate {

inline constexpr std::uint32_t heap_alloc_target = 0x32a3bbu;
inline constexpr std::uint32_t cdecl_arg_cleanup_bytes = 0x10u;

struct RendererBucketTable {
    std::uint32_t capacity;
    std::uint32_t reserved04;
    std::uint32_t indices_a_ptr;
    std::uint32_t hashes_a_ptr;
    std::uint32_t hashes_b_ptr;
    std::uint32_t indices_b_ptr;
};
static_assert(offsetof(RendererBucketTable, capacity) == 0x0u);
static_assert(offsetof(RendererBucketTable, indices_a_ptr) == 0x8u);
static_assert(offsetof(RendererBucketTable, hashes_a_ptr) == 0xcu);
static_assert(offsetof(RendererBucketTable, hashes_b_ptr) == 0x10u);
static_assert(offsetof(RendererBucketTable, indices_b_ptr) == 0x14u);

namespace renderer_bucket_table_allocate {

enum class Access : unsigned {
    hashes_a_write,
    indices_a_write,
    capacity_write,
    hashes_b_write,
    indices_b_write,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue();
    const std::uint32_t table = frame.table_ptr();
    const std::uint32_t cap = frame.capacity();

    const std::uint32_t hashes_a = frame.alloc_hashes_a(heap_alloc_target);
    frame.push_word_bytes_for_indices_a();
    memory.store32(hashes_a_write, table + offsetof(RendererBucketTable, hashes_a_ptr), hashes_a);

    const std::uint32_t indices_a = frame.call_alloc_indices_a(heap_alloc_target);
    frame.push_dword_bytes_for_hashes_b();
    memory.store32(indices_a_write, table + offsetof(RendererBucketTable, indices_a_ptr), indices_a);
    memory.store32(capacity_write, table + offsetof(RendererBucketTable, capacity), cap);

    const std::uint32_t hashes_b = frame.call_alloc_hashes_b(heap_alloc_target);
    frame.push_word_bytes_for_indices_b();
    memory.store32(hashes_b_write, table + offsetof(RendererBucketTable, hashes_b_ptr), hashes_b);

    const std::uint32_t indices_b = frame.call_alloc_indices_b(heap_alloc_target);
    frame.cleanup_args_and_pop_ebp();
    memory.store32(indices_b_write, table + offsetof(RendererBucketTable, indices_b_ptr), indices_b);
    frame.finish();
    return Outcome::allocated;
}

} // namespace renderer_bucket_table_allocate
} // namespace halo2::native_renderer_bucket_table_allocate
