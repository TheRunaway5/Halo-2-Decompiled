#pragma once
// Native TU1.5 sound channels datum pools disposer (228540).
// Pure logic: zeroes the 0x13-dword headers of both sound channel pools (0x52648C,
// 0x526490), invokes each pool's allocator vtable slot +4 (free) when its stored
// allocator pointer (+0x30) is non-null, and clears both global pointers to null.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channels_pools_dispose {

inline constexpr std::uint32_t pool_a_global = 0x52d68cu;
inline constexpr std::uint32_t pool_b_global = 0x52d690u;
inline constexpr std::uint32_t header_clear_dwords = 0x13u;
inline constexpr std::uint32_t vtable_free_offset = 0x4u;

struct DatumArrayHeader {
    std::uint8_t reserved[0x30];
    std::uint32_t allocator_ptr;
};
static_assert(offsetof(DatumArrayHeader, allocator_ptr) == 0x30u);

namespace sound_channels_pools_dispose {

enum class Access : unsigned {
    pool_a_ptr_read,
    pool_a_allocator_read,
    pool_a_clear_write,
    pool_a_vtable_read,
    pool_a_free_slot_read,
    pool_b_ptr_read,
    pool_b_allocator_read,
    pool_b_clear_write,
    pool_b_vtable_read,
    pool_b_free_slot_read,
    pool_a_clear_global_write,
    pool_b_clear_global_write,
};

enum class Outcome : unsigned {
    neither_freed,
    first_freed_only,
    second_freed_only,
    both_freed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebx_esi();
    const std::uint32_t pool_a = memory.load32(pool_a_ptr_read, pool_a_global);
    const std::uint32_t alloc_a = memory.load32(pool_a_allocator_read, pool_a + offsetof(DatumArrayHeader, allocator_ptr));
    const bool free_a = frame.prepare_clear_a(pool_a, alloc_a, header_clear_dwords);
    while (frame.has_remaining_dwords()) {
        memory.store32(pool_a_clear_write, frame.cursor_ptr(), 0u);
        frame.step_clear_cursor();
    }
    if (free_a) {
        const std::uint32_t vt_a = memory.load32(pool_a_vtable_read, alloc_a);
        frame.push_and_set_this_a(pool_a, alloc_a);
        const std::uint32_t fn_a = memory.load32(pool_a_free_slot_read, vt_a + vtable_free_offset);
        frame.call_free_a(fn_a);
    }

    const std::uint32_t pool_b = memory.load32(pool_b_ptr_read, pool_b_global);
    const std::uint32_t alloc_b = memory.load32(pool_b_allocator_read, pool_b + offsetof(DatumArrayHeader, allocator_ptr));
    const bool free_b = frame.prepare_clear_b(pool_b, alloc_b, header_clear_dwords);
    while (frame.has_remaining_dwords()) {
        memory.store32(pool_b_clear_write, frame.cursor_ptr(), 0u);
        frame.step_clear_cursor();
    }
    if (free_b) {
        const std::uint32_t vt_b = memory.load32(pool_b_vtable_read, alloc_b);
        frame.push_and_set_this_b(pool_b, alloc_b);
        const std::uint32_t fn_b = memory.load32(pool_b_free_slot_read, vt_b + vtable_free_offset);
        frame.call_free_b(fn_b);
    }

    frame.pop_edi_esi();
    memory.store32(pool_a_clear_global_write, pool_a_global, 0u);
    memory.store32(pool_b_clear_global_write, pool_b_global, 0u);
    frame.finish();

    if (free_a && free_b) return Outcome::both_freed;
    if (free_a) return Outcome::first_freed_only;
    if (free_b) return Outcome::second_freed_only;
    return Outcome::neither_freed;
}

} // namespace sound_channels_pools_dispose
} // namespace halo2::native_sound_channels_pools_dispose
