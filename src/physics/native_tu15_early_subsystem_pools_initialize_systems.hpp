#pragma once
// Native TU1.5 early subsystem pools initializer (1C5F00).
// Pure logic: allocates a 4-byte root slot from the early bump arena (0x4ED650/0x4ED654),
// registers it via 0x1656A0, publishes and zeroes it at 0x526230, then runs the early
// sound pool allocator (1F15B0) and four startup pool initializers.
#include <cstddef>
#include <cstdint>

namespace halo2::native_early_subsystem_pools_initialize {

inline constexpr std::uint32_t arena_cursor_global = 0x4f2954u;
inline constexpr std::uint32_t arena_base_global = 0x4f2950u;
inline constexpr std::uint32_t arena_tag_global = 0x4f295cu;
inline constexpr std::uint32_t early_pool_ptr_global = 0x52be44u;
inline constexpr std::uint32_t root_slot_bytes = 0x4u;
inline constexpr std::uint32_t register_alloc_target = 0x166a80u;
inline constexpr std::uint32_t init_pool_a_target = 0x22cdc0u;
inline constexpr std::uint32_t init_pool_b_target = 0x1d6ee0u;
inline constexpr std::uint32_t init_pool_c_target = 0x149630u;
inline constexpr std::uint32_t init_pool_d_target = 0x149680u;

namespace early_subsystem_pools_initialize {

enum class Access : unsigned {
    arena_cursor_read,
    arena_base_read,
    arena_cursor_write,
    local_size_write,
    early_pool_ptr_write,
    early_pool_zero_write,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ecx();
    const std::uint32_t cursor = memory.load32(arena_cursor_read, arena_cursor_global);
    const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);
    const std::uint32_t next_cursor = frame.compute_slot_and_next_cursor(cursor, base);
    memory.store32(arena_cursor_write, arena_cursor_global, next_cursor);
    const std::uint32_t size_slot = frame.prepare_register_call();
    memory.store32(local_size_write, size_slot, root_slot_bytes);
    frame.call_register_alloc(register_alloc_target);
    const std::uint32_t slot_ptr = frame.slot_ptr();
    memory.store32(early_pool_ptr_write, early_pool_ptr_global, slot_ptr);
    memory.store32(early_pool_zero_write, slot_ptr, 0u);
    frame.call_early_sound_pool();
    frame.call_startup_initializers(init_pool_a_target, init_pool_b_target, init_pool_c_target, init_pool_d_target);
    frame.finish();
    return Outcome::initialized;
}

} // namespace early_subsystem_pools_initialize
} // namespace halo2::native_early_subsystem_pools_initialize
