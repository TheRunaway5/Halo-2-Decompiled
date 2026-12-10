#pragma once
// Native TU1.5 renderer storage globals initializer (133760).
// Pure logic: allocates the 0x452E8-byte renderer storage backing block (calling
// the null-guard handler 0x2D817E on failure), stores it at 0x518434, and initializes
// the primary (0x54FAD8) and secondary (0x5525B8, offset +0x22974) storage pools via 1360F0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_storage_globals_initialize {

inline constexpr std::uint32_t backing_buffer_global = 0x51df44u;
inline constexpr std::uint32_t primary_pool_global = 0x556e18u;
inline constexpr std::uint32_t secondary_pool_global = 0x5598f8u;
inline constexpr std::uint32_t secondary_buffer_offset = 0x22974u;
inline constexpr std::uint32_t stack_frame_bytes = 0x18u;
inline constexpr std::uint32_t backing_alloc_bytes = 0x452e8u;
inline constexpr std::uint32_t backing_alloc_flags = 0x101000u;
inline constexpr std::uint32_t backing_alloc_align = 0x4u;
inline constexpr std::uint32_t backing_alloc_tag = 0x0u;
inline constexpr std::uint32_t backing_alloc_target = 0x33b3acu;
inline constexpr std::uint32_t alloc_fail_handler_target = 0x2dbc2eu;

inline constexpr std::uint16_t primary_limit_0 = 0x1u;
inline constexpr std::uint16_t primary_limit_a = 0x80u;
inline constexpr std::uint16_t primary_limit_opt = 0x40u;
inline constexpr std::uint16_t primary_limit_b = 0x100u;
inline constexpr std::uint16_t primary_limit_c = 0x180u;
inline constexpr std::uint16_t primary_limit_tail = 0x0u;

inline constexpr std::uint16_t secondary_limit_0 = 0x6u;
inline constexpr std::uint16_t secondary_limit_a = 0x40u;
inline constexpr std::uint16_t secondary_limit_opt = 0x1u;
inline constexpr std::uint16_t secondary_limit_b = 0x80u;
inline constexpr std::uint16_t secondary_limit_c = 0x60u;
inline constexpr std::uint16_t secondary_limit_tail = 0x100u;

namespace renderer_storage_globals_initialize {

enum class Access : unsigned {
    primary_lim0_write,
    primary_lim1_write,
    primary_lim2_write,
    primary_lim3_write,
    primary_lim4_write,
    primary_lim5_write,
    secondary_lim0_write,
    secondary_lim1_write,
    secondary_lim2_write,
    secondary_lim3_write,
    secondary_lim4_write,
    secondary_lim5_write,
    backing_buffer_write,
    backing_buffer_read,
};

enum class Outcome : unsigned {
    allocated_ok,
    alloc_failed_then_initialized,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue_and_push_alloc_args();
    memory.store16(primary_lim0_write, frame.esp_off(0x18u), primary_limit_0);
    memory.store16(primary_lim1_write, frame.esp_off(0x1au), primary_limit_a);
    memory.store16(primary_lim2_write, frame.esp_off(0x1cu), primary_limit_opt);
    memory.store16(primary_lim3_write, frame.esp_off(0x1eu), primary_limit_b);
    memory.store16(primary_lim4_write, frame.esp_off(0x20u), primary_limit_c);
    memory.store16(primary_lim5_write, frame.esp_off(0x22u), primary_limit_tail);
    memory.store16(secondary_lim0_write, frame.esp_off(0x24u), secondary_limit_0);
    memory.store16(secondary_lim1_write, frame.esp_off(0x26u), secondary_limit_a);
    memory.store16(secondary_lim2_write, frame.esp_off(0x28u), secondary_limit_opt);
    memory.store16(secondary_lim3_write, frame.esp_off(0x2au), secondary_limit_b);
    memory.store16(secondary_lim4_write, frame.esp_off(0x2cu), secondary_limit_c);
    memory.store16(secondary_lim5_write, frame.esp_off(0x2eu), secondary_limit_tail);

    const std::uint32_t block = frame.call_backing_alloc(backing_alloc_target);
    const bool failed = frame.is_null_block(block);
    if (failed) {
        frame.call_fail_handler(alloc_fail_handler_target);
    }

    frame.prepare_primary_pool(block, primary_pool_global);
    memory.store32(backing_buffer_write, backing_buffer_global, block);
    frame.call_init_primary();

    const std::uint32_t base = memory.load32(backing_buffer_read, backing_buffer_global);
    frame.prepare_secondary_pool(base, secondary_pool_global);
    frame.call_init_secondary();
    frame.finish();
    return failed ? Outcome::alloc_failed_then_initialized : Outcome::allocated_ok;
}

} // namespace renderer_storage_globals_initialize
} // namespace halo2::native_renderer_storage_globals_initialize
