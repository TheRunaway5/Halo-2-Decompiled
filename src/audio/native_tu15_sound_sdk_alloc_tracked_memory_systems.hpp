#pragma once
// Pure native logic for DirectSound tracked arena/pool allocator (0x00387A32).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_alloc_tracked_memory {

inline constexpr std::uint32_t kArenaAllocatorPtrAddr = 0x3911ecu;
inline constexpr std::uint32_t kArenaAllocTarget = 0x38a687u;
inline constexpr std::uint32_t kPoolAllocFallbackTarget = 0x38796cu;
inline constexpr std::uint32_t kPoolHeaderMagic = 0x6c6f6f70u;

struct PoolHeader {
    std::uint32_t magic;
};
static_assert(offsetof(PoolHeader, magic) == 0x0u);

namespace sound_sdk_alloc_tracked_memory {

enum class Access : unsigned {
    arena_ptr_r,
    arg_size_r,
    arg_zero_arena_r,
    arg_zero_pool_r,
    arg_tag_pool_r,
    pool_magic_w,
};

enum class Outcome : unsigned {
    allocated_arena_unzeroed,
    allocated_arena_zeroed,
    allocated_pool_fallback,
    alloc_failed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t arena = memory.load32(Access::arena_ptr_r, kArenaAllocatorPtrAddr);
    const bool has_arena = !control.test_arena_and_push_esi(arena);
    const std::uint32_t size = memory.load32(Access::arg_size_r, control.esp() + 0xcu);
    std::uint32_t ptr = 0u;
    bool zeroed_arena = false;
    bool skip_pool_test = false;

    if (has_arena) {
        ptr = control.call_arena_alloc(size);
        if (control.test_zero32(ptr)) {
            skip_pool_test = true;
        } else {
            const std::uint32_t zero_flag = memory.load32(Access::arg_zero_arena_r, control.esp() + 0x10u);
            if (!control.equals_zero(zero_flag)) {
                control.zero_arena_block(ptr, size);
                zeroed_arena = true;
            }
        }
    } else {
        control.zero_edx();
    }

    if (!skip_pool_test && !control.test_zero32(ptr)) {
        control.finish(ptr);
        return zeroed_arena ? Outcome::allocated_arena_zeroed : Outcome::allocated_arena_unzeroed;
    }

    const std::uint32_t zero_pool = memory.load32(Access::arg_zero_pool_r, control.esp() + 0x10u);
    control.push_pool_zero_and_bump_size(zero_pool, size);
    const std::uint32_t tag_pool = memory.load32(Access::arg_tag_pool_r, control.esp() + 0x10u);
    std::uint32_t pool_ptr = control.call_pool_alloc(tag_pool);
    if (control.test_zero32(pool_ptr)) {
        control.finish(pool_ptr);
        return Outcome::alloc_failed;
    }
    memory.store32(Access::pool_magic_w, pool_ptr + std::uint32_t(offsetof(PoolHeader, magic)), kPoolHeaderMagic);
    pool_ptr = control.advance_past_header(pool_ptr);
    control.finish(pool_ptr);
    return Outcome::allocated_pool_fallback;
}

} // namespace sound_sdk_alloc_tracked_memory
} // namespace halo2::native_sound_sdk_alloc_tracked_memory
