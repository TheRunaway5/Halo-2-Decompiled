#pragma once
// Pure native domain logic for D3D visibility query end pushbuffer packet (405560).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_end_visibility_query {

inline constexpr std::uint32_t kD3dDeviceGlobalPtrAddr = 0x411568u;
inline constexpr std::uint32_t kPushBufferMinSpaceAddr = 0x412728u;
inline constexpr std::uint32_t kFlushPushBufferTarget = 0x404bc0u;
inline constexpr std::uint32_t kKickPushBufferTarget = 0x404760u;
inline constexpr std::uint32_t kNv2aEndVisibilityCmd = 0x417fcu;

struct D3dVisibilityDevice {
    std::uint32_t put_ptr;
    std::uint32_t limit_ptr;
    std::uint32_t flags;
};
static_assert(offsetof(D3dVisibilityDevice, put_ptr) == 0u);
static_assert(offsetof(D3dVisibilityDevice, limit_ptr) == 4u);
static_assert(offsetof(D3dVisibilityDevice, flags) == 8u);

namespace lens_query_end_visibility_query {

enum class Access : unsigned {
    device_ptr_r,
    push_put_r,
    push_limit_r,
    min_space_r,
    pb_cmd_w,
    pb_arg0_w,
    push_put_w,
    device_flags_r,
    device_flags_w,
};

enum class Outcome : unsigned {
    inline_no_kick,
    inline_kicked,
    flushed_no_kick,
    flushed_kicked,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t dev = memory.load32(Access::device_ptr_r, kD3dDeviceGlobalPtrAddr);
    std::uint32_t put = memory.load32(Access::push_put_r, dev + offsetof(D3dVisibilityDevice, put_ptr));
    const std::uint32_t lim = memory.load32(Access::push_limit_r, dev + offsetof(D3dVisibilityDevice, limit_ptr));
    bool flushed = false;
    if (adapter.needs_flush(put, lim)) {
        flushed = true;
        const std::uint32_t min_sp = memory.load32(Access::min_space_r, kPushBufferMinSpaceAddr);
        put = adapter.flush_push_buffer(min_sp);
    }
    memory.store32(Access::pb_cmd_w, put + 0u, kNv2aEndVisibilityCmd);
    memory.store32(Access::pb_arg0_w, put + 4u, 0u);
    const std::uint32_t next_put = adapter.advance_put(put);
    memory.store32(Access::push_put_w, dev + offsetof(D3dVisibilityDevice, put_ptr), next_put);
    const std::uint32_t flags = memory.load32(Access::device_flags_r, dev + offsetof(D3dVisibilityDevice, flags));
    const std::uint32_t cleared = adapter.clear_active_flags_and_test_kick(flags);
    memory.store32(Access::device_flags_w, dev + offsetof(D3dVisibilityDevice, flags), cleared);
    const bool kick = adapter.pop_esi_and_needs_kick();
    if (kick) adapter.kick_push_buffer();
    adapter.finish();
    return static_cast<Outcome>((flushed ? 2u : 0u) + (kick ? 1u : 0u));
}

} // namespace lens_query_end_visibility_query
} // namespace halo2::native_lens_query_end_visibility_query
