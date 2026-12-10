#pragma once
// Native TU1.5 sound voices datum pool allocator (1D2620).
// Pure logic: allocates a 0x1409B-byte block via the global allocator vtable at 0x46FBF8;
// when non-null, initializes the datum array via 16D070 (count=0x200, stride=0xA0, align=4),
// sets flag bit 0x4 at +0x2A, and publishes the pool pointer at 0x526248.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_voices_pool_allocate {

inline constexpr std::uint32_t allocator_ptr_global = 0x474cb8u;
inline constexpr std::uint32_t voices_pool_global = 0x52be5cu;
inline constexpr std::uint32_t pool_alloc_bytes = 0x1409bu;
inline constexpr std::uint32_t pool_name_ptr = 0x461adcu;
inline constexpr std::uint32_t pool_alignment = 0x4u;
inline constexpr std::uint32_t pool_element_stride = 0xa0u;
inline constexpr std::uint32_t pool_element_count = 0x200u;
inline constexpr std::uint8_t pool_flag_bit = 0x4u;

struct DatumArrayFlags {
    std::uint8_t reserved[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(DatumArrayFlags, flags) == 0x2au);

namespace sound_voices_pool_allocate {

enum class Access : unsigned {
    allocator_ptr_read,
    vtable_ptr_read,
    vtable_alloc_slot_read,
    pool_flags_read,
    pool_flags_write,
    voices_pool_write,
};

enum class Outcome : unsigned {
    alloc_null,
    allocated_and_initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t allocator = memory.load32(allocator_ptr_read, allocator_ptr_global);
    const std::uint32_t vtable = memory.load32(vtable_ptr_read, allocator);
    frame.push_regs_and_alloc_size(allocator, pool_alloc_bytes);
    const std::uint32_t alloc_fn = memory.load32(vtable_alloc_slot_read, vtable);
    const std::uint32_t pool = frame.call_alloc(alloc_fn);
    const bool non_null = frame.is_nonzero_ptr(pool);
    if (non_null) {
        frame.init_datum_array(allocator, pool_name_ptr, pool, pool_alignment, pool_element_stride, pool_element_count);
        const std::uint8_t old_flags = memory.load8(pool_flags_read, pool + offsetof(DatumArrayFlags, flags));
        const std::uint8_t new_flags = frame.or_flag_bit(old_flags, pool_flag_bit);
        memory.store8(pool_flags_write, pool + offsetof(DatumArrayFlags, flags), new_flags);
        frame.pop_ebx();
    }
    frame.pop_edi();
    memory.store32(voices_pool_write, voices_pool_global, pool);
    frame.finish();
    return non_null ? Outcome::allocated_and_initialized : Outcome::alloc_null;
}

} // namespace sound_voices_pool_allocate
} // namespace halo2::native_sound_voices_pool_allocate
