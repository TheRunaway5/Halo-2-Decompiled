#pragma once
// Pure native logic for DirectSound kernel pool allocation with optional zero-fill (0x0038796C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_alloc_pool_block {

inline constexpr std::uint32_t kAllocPoolImportAddr = 0x41b79cu;
inline constexpr std::uint32_t kQueryBlockSizeImportAddr = 0x41b7ecu;
inline constexpr std::uint32_t kPoolCounterPtrAddr = 0x3912a4u;

struct PoolCounterSlot {
    std::uint32_t allocated_bytes;
};
static_assert(offsetof(PoolCounterSlot, allocated_bytes) == 0x0u);

namespace sound_sdk_alloc_pool_block {

enum class Access : unsigned {
    arg_tag_r,
    arg_size_r,
    alloc_fn_r,
    query_size_fn_r,
    counter_ptr_r,
    counter_rmw_r,
    counter_rmw_w,
    arg_zero_flag_r,
};

enum class Outcome : unsigned {
    alloc_failed,
    allocated_unzeroed,
    allocated_zeroed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_esi();
    const std::uint32_t tag = memory.load32(Access::arg_tag_r, control.esp() + 8u);
    control.push_tag(tag);
    const std::uint32_t size = memory.load32(Access::arg_size_r, control.esp() + 0x10u);
    control.push_size(size);
    const std::uint32_t alloc_fn = memory.load32(Access::alloc_fn_r, kAllocPoolImportAddr);
    const std::uint32_t block = control.call_alloc(alloc_fn);
    if (control.test_zero32(block)) {
        control.finish(block);
        return Outcome::alloc_failed;
    }
    control.push_block(block);
    const std::uint32_t query_fn = memory.load32(Access::query_size_fn_r, kQueryBlockSizeImportAddr);
    const std::uint32_t actual_size = control.call_query_size(query_fn);
    const std::uint32_t counter_ptr = memory.load32(Access::counter_ptr_r, kPoolCounterPtrAddr);
    const std::uint32_t cur_total = memory.load32(Access::counter_rmw_r, counter_ptr + std::uint32_t(offsetof(PoolCounterSlot, allocated_bytes)));
    memory.store32(Access::counter_rmw_w, counter_ptr + std::uint32_t(offsetof(PoolCounterSlot, allocated_bytes)), control.add32(cur_total, actual_size));
    const std::uint32_t zero_flag = memory.load32(Access::arg_zero_flag_r, control.esp() + 0x10u);
    if (control.equals_zero(zero_flag)) {
        control.finish(block);
        return Outcome::allocated_unzeroed;
    }
    control.zero_memory(block, actual_size);
    control.finish(block);
    return Outcome::allocated_zeroed;
}

} // namespace sound_sdk_alloc_pool_block
} // namespace halo2::native_sound_sdk_alloc_pool_block
