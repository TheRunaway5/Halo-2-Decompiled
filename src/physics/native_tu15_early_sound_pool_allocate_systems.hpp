#pragma once
// Native TU1.5 early sound pool allocator (1F15B0).
// Pure logic: lazily allocates a 0x1F40-byte early pool from the bump arena
// (0x4ED650/0x4ED654), registers it via 0x1656A0, and publishes the pointer at 0x52625C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_early_sound_pool_allocate {

inline constexpr std::uint32_t pool_ptr_global = 0x52be70u;
inline constexpr std::uint32_t arena_cursor_global = 0x4f2954u;
inline constexpr std::uint32_t arena_base_global = 0x4f2950u;
inline constexpr std::uint32_t arena_tag_global = 0x4f295cu;
inline constexpr std::uint32_t pool_size_bytes = 0x1f40u;
inline constexpr std::uint32_t pool_alignment = 0x4u;
inline constexpr std::uint32_t register_alloc_target = 0x166a80u;

namespace early_sound_pool_allocate {

enum class Access : unsigned {
    pool_ptr_read,
    arena_cursor_read,
    arena_base_read,
    arena_cursor_write,
    local_size_write,
    pool_ptr_write,
};

enum class Outcome : unsigned {
    already_allocated,
    allocated,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ecx();
    const std::uint32_t existing = memory.load32(pool_ptr_read, pool_ptr_global);
    if (frame.is_nonzero_ptr(existing)) {
        frame.finish_early();
        return Outcome::already_allocated;
    }

    const std::uint32_t cursor = memory.load32(arena_cursor_read, arena_cursor_global);
    const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);
    const std::uint32_t next_cursor = frame.compute_pool_and_next_cursor(cursor, base);
    memory.store32(arena_cursor_write, arena_cursor_global, next_cursor);
    const std::uint32_t size_slot = frame.prepare_register_call();
    memory.store32(local_size_write, size_slot, pool_size_bytes);
    frame.call_register_alloc(register_alloc_target);
    const std::uint32_t pool_ptr = frame.pop_edi_and_get_pool_ptr();
    memory.store32(pool_ptr_write, pool_ptr_global, pool_ptr);
    frame.finish_allocated();
    return Outcome::allocated;
}

} // namespace early_sound_pool_allocate
} // namespace halo2::native_early_sound_pool_allocate
