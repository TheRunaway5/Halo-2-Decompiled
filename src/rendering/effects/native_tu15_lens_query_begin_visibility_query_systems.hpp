#pragma once
// Pure native domain logic for D3D visibility query begin pushbuffer packet (4026B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_begin_visibility_query {

inline constexpr std::uint32_t kD3dDeviceGlobalPtrAddr = 0x411568u;
inline constexpr std::uint32_t kPushBufferMinSpaceAddr = 0x412728u;
inline constexpr std::uint32_t kResolveSlotTarget = 0x402650u;
inline constexpr std::uint32_t kFlushPushBufferTarget = 0x404bc0u;
inline constexpr std::uint32_t kEOutOfMemory = 0x8007000eu;
inline constexpr std::uint32_t kNv2aBeginVisibilityCmd = 0x817ccu;

struct D3dPushBufferDevice {
    std::uint32_t put_ptr;
    std::uint32_t limit_ptr;
    std::uint32_t pad_08[9];
    std::uint32_t current_fence;
};
static_assert(offsetof(D3dPushBufferDevice, put_ptr) == 0x0u);
static_assert(offsetof(D3dPushBufferDevice, limit_ptr) == 0x4u);
static_assert(offsetof(D3dPushBufferDevice, current_fence) == 0x2cu);

namespace lens_query_begin_visibility_query {

enum class Access : unsigned {
    device_ptr_r,
    device_fence_r,
    slot_fence_w,
    push_put_r,
    push_limit_r,
    min_space_r,
    pb_cmd_w,
    pb_arg0_w,
    pb_addr_w,
    push_put_w,
};

enum class Outcome : unsigned {
    out_of_memory,
    emitted_inline,
    emitted_after_flush,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t slot = adapter.enter_and_resolve_slot();
    if (slot == 0u) {
        adapter.epilog_oom();
        return Outcome::out_of_memory;
    }
    adapter.push_edi();
    const std::uint32_t dev = memory.load32(Access::device_ptr_r, kD3dDeviceGlobalPtrAddr);
    const std::uint32_t fence = memory.load32(Access::device_fence_r, dev + offsetof(D3dPushBufferDevice, current_fence));
    memory.store32(Access::slot_fence_w, slot + 0u, fence);
    std::uint32_t put = memory.load32(Access::push_put_r, dev + offsetof(D3dPushBufferDevice, put_ptr));
    const std::uint32_t lim = memory.load32(Access::push_limit_r, dev + offsetof(D3dPushBufferDevice, limit_ptr));
    bool flushed = false;
    if (adapter.needs_flush(put, lim)) {
        flushed = true;
        const std::uint32_t min_sp = memory.load32(Access::min_space_r, kPushBufferMinSpaceAddr);
        put = adapter.flush_push_buffer(min_sp);
    }
    memory.store32(Access::pb_cmd_w, put + 0u, kNv2aBeginVisibilityCmd);
    const std::uint32_t masked_slot = adapter.mask_slot_lo(slot);
    memory.store32(Access::pb_arg0_w, put + 4u, 0u);
    const std::uint32_t gpu_slot = adapter.tag_slot_gpu(masked_slot);
    memory.store32(Access::pb_addr_w, put + 8u, gpu_slot);
    const std::uint32_t next_put = adapter.advance_put(put);
    memory.store32(Access::push_put_w, dev + offsetof(D3dPushBufferDevice, put_ptr), next_put);
    adapter.epilog_ok();
    return flushed ? Outcome::emitted_after_flush : Outcome::emitted_inline;
}

} // namespace lens_query_begin_visibility_query
} // namespace halo2::native_lens_query_begin_visibility_query
