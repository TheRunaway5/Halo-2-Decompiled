#pragma once
// Pure native domain logic for D3D visibility query result readback (402710).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_read_visibility_query_result {

inline constexpr std::uint32_t kD3dDeviceGlobalPtrAddr = 0x411568u;
inline constexpr std::uint32_t kKickPushBufferTarget = 0x404760u;
inline constexpr std::uint32_t kD3dErrTestIncomplete = 0x88760828u;

struct VisibilityQuerySlot {
    std::uint32_t timestamp_lo;
    std::uint32_t timestamp_hi;
    std::uint32_t pass_count;
    std::uint32_t status_sentinel;
};
static_assert(sizeof(VisibilityQuerySlot) == 0x10u);
static_assert(offsetof(VisibilityQuerySlot, pass_count) == 0x8u);
static_assert(offsetof(VisibilityQuerySlot, status_sentinel) == 0xcu);

namespace lens_query_read_visibility_query_result {

enum class Access : unsigned {
    device_ptr_r,
    page_ptr_r,
    slot_sentinel_r,
    slot_fence_r,
    device_fence_r,
    slot_count_r,
    arg_out_count_r,
    out_count_w,
    slot_ts_lo_r,
    out_ts_lo_w,
    slot_ts_hi_r,
    out_ts_hi_w,
};

enum class Outcome : unsigned {
    incomplete_no_kick,
    incomplete_kicked,
    ready_count_only,
    ready_with_timestamp,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t dev = memory.load32(Access::device_ptr_r, kD3dDeviceGlobalPtrAddr);
    const std::uint32_t page_idx = adapter.enter_and_split_handle();
    const std::uint32_t page = memory.load32(Access::page_ptr_r, dev + 0x7d4u + page_idx * 4u);
    const std::uint32_t slot_off = adapter.shift_slot_index();
    const std::uint32_t sentinel = memory.load32(Access::slot_sentinel_r, page + slot_off + offsetof(VisibilityQuerySlot, status_sentinel));
    const std::uint32_t slot = adapter.finish_slot_ptr(slot_off, page);
    if (adapter.is_incomplete(sentinel)) {
        const std::uint32_t sfence = memory.load32(Access::slot_fence_r, slot + 0u);
        const std::uint32_t dfence = memory.load32(Access::device_fence_r, dev + 0x2cu);
        bool kicked = false;
        if (adapter.fences_equal(sfence, dfence)) {
            kicked = true;
            adapter.kick_push_buffer();
        }
        adapter.epilog_incomplete();
        return kicked ? Outcome::incomplete_kicked : Outcome::incomplete_no_kick;
    }
    const bool has_ts_out = adapter.has_timestamp_out();
    const std::uint32_t count = memory.load32(Access::slot_count_r, slot + offsetof(VisibilityQuerySlot, pass_count));
    const std::uint32_t out_count_ptr = memory.load32(Access::arg_out_count_r, adapter.esp_off(0xcu));
    memory.store32(Access::out_count_w, out_count_ptr, count);
    if (has_ts_out) {
        const std::uint32_t ts_out = adapter.timestamp_out_ptr();
        const std::uint32_t ts_lo = memory.load32(Access::slot_ts_lo_r, slot + offsetof(VisibilityQuerySlot, timestamp_lo));
        memory.store32(Access::out_ts_lo_w, ts_out + 0u, ts_lo);
        const std::uint32_t ts_hi = memory.load32(Access::slot_ts_hi_r, slot + offsetof(VisibilityQuerySlot, timestamp_hi));
        memory.store32(Access::out_ts_hi_w, ts_out + 4u, ts_hi);
        adapter.epilog_ready();
        return Outcome::ready_with_timestamp;
    }
    adapter.epilog_ready();
    return Outcome::ready_count_only;
}

} // namespace lens_query_read_visibility_query_result
} // namespace halo2::native_lens_query_read_visibility_query_result
