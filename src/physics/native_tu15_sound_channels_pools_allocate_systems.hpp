#pragma once
// Native TU1.5 sound channels datum pools allocator (2284C0).
// Pure logic: allocates and initializes two sound datum pools (0x1450 bytes -> 0x52648C
// and 0x850 bytes -> 0x526490) via the allocator vtable at 0x46FBF8 and 16D070, setting
// flag bit 0x4 at +0x2A on each non-null pool.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channels_pools_allocate {

inline constexpr std::uint32_t allocator_ptr_global = 0x474cb8u;
inline constexpr std::uint32_t pool_a_global = 0x52d68cu;
inline constexpr std::uint32_t pool_b_global = 0x52d690u;
inline constexpr std::uint32_t pool_a_bytes = 0x1450u;
inline constexpr std::uint32_t pool_a_name_ptr = 0x4638a4u;
inline constexpr std::uint32_t pool_a_stride = 0xa0u;
inline constexpr std::uint32_t pool_a_count = 0x20u;
inline constexpr std::uint32_t pool_b_bytes = 0x850u;
inline constexpr std::uint32_t pool_b_name_ptr = 0x463894u;
inline constexpr std::uint32_t pool_b_stride = 0x40u;
inline constexpr std::uint32_t pool_b_count = 0x20u;
inline constexpr std::uint8_t pool_flag_bit = 0x4u;

struct DatumArrayFlags {
    std::uint8_t reserved[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumArrayFlags, flags) == 0x2au);

namespace sound_channels_pools_allocate {

enum class Access : unsigned {
    alloc_a_ptr_read,
    alloc_a_vtable_read,
    alloc_a_slot_read,
    pool_a_flags_read,
    pool_a_flags_write,
    alloc_b_ptr_read,
    alloc_b_vtable_read,
    pool_a_global_write,
    alloc_b_slot_read,
    pool_b_flags_read,
    pool_b_flags_write,
    pool_b_global_write,
};

enum class Outcome : unsigned {
    both_null,
    first_only,
    second_only,
    both_allocated,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t alloc_a = memory.load32(alloc_a_ptr_read, allocator_ptr_global);
    const std::uint32_t vt_a = memory.load32(alloc_a_vtable_read, alloc_a);
    frame.prologue_and_push_a(alloc_a, pool_a_bytes);
    const std::uint32_t fn_a = memory.load32(alloc_a_slot_read, vt_a);
    const std::uint32_t pool_a = frame.call_alloc_a(fn_a);
    const bool ok_a = frame.is_nonzero_ptr(pool_a);
    if (ok_a) {
        frame.init_pool_a(alloc_a, pool_a_name_ptr, pool_a, pool_a_stride, pool_a_count);
        const std::uint8_t flg = memory.load8(pool_a_flags_read, pool_a + offsetof(DatumArrayFlags, flags));
        memory.store8(pool_a_flags_write, pool_a + offsetof(DatumArrayFlags, flags), frame.or_flag_bit(flg, pool_flag_bit));
    }

    const std::uint32_t alloc_b = memory.load32(alloc_b_ptr_read, allocator_ptr_global);
    const std::uint32_t vt_b = memory.load32(alloc_b_vtable_read, alloc_b);
    frame.push_b_size(pool_b_bytes);
    memory.store32(pool_a_global_write, pool_a_global, pool_a);
    frame.set_edi_allocator(alloc_b);
    const std::uint32_t fn_b = memory.load32(alloc_b_slot_read, vt_b);
    const std::uint32_t pool_b = frame.call_alloc_b(fn_b);
    const bool ok_b = frame.is_nonzero_ptr(pool_b);
    if (ok_b) {
        frame.init_pool_b(alloc_b, pool_b_name_ptr, pool_b, pool_b_stride, pool_b_count);
        const std::uint8_t flg = memory.load8(pool_b_flags_read, pool_b + offsetof(DatumArrayFlags, flags));
        memory.store8(pool_b_flags_write, pool_b + offsetof(DatumArrayFlags, flags), frame.or_flag_bit(flg, pool_flag_bit));
    }

    frame.pop_edi();
    memory.store32(pool_b_global_write, pool_b_global, pool_b);
    frame.finish();

    if (ok_a && ok_b) return Outcome::both_allocated;
    if (ok_a) return Outcome::first_only;
    if (ok_b) return Outcome::second_only;
    return Outcome::both_null;
}

} // namespace sound_channels_pools_allocate
} // namespace halo2::native_sound_channels_pools_allocate
