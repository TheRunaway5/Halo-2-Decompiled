#pragma once
// Pure native domain logic for D3D visibility query slot page lookup/allocation (402650).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_resolve_visibility_query_slot {

inline constexpr std::uint32_t kD3dDeviceGlobalPtrAddr = 0x411568u;
inline constexpr std::uint32_t kQueryPageBytes = 0x1000u;
inline constexpr std::uint32_t kQueryPageAllocFlags = 0xa1800000u;
inline constexpr std::uint32_t kAllocQueryPageTarget = 0x2da8b0u;

struct D3dDeviceVisibilityState {
    std::uint32_t pad_00[2];
    std::uint8_t state_flags;
    std::uint8_t pad_09[0x7cbu];
    std::uint32_t page_table[1];
};
static_assert(offsetof(D3dDeviceVisibilityState, state_flags) == 0x8u);
static_assert(offsetof(D3dDeviceVisibilityState, page_table) == 0x7d4u);

struct VisibilityQuerySlot {
    std::uint32_t fence_lo;
    std::uint32_t fence_hi;
    std::uint32_t pass_count;
    std::uint32_t status_sentinel;
};
static_assert(sizeof(VisibilityQuerySlot) == 0x10u);
static_assert(offsetof(VisibilityQuerySlot, status_sentinel) == 0xcu);

namespace lens_query_resolve_visibility_query_slot {

enum class Access : unsigned {
    device_ptr_r,
    page_entry_r,
    page_entry_w,
    page_entry_reload_r,
    device_flags_r,
    slot_sentinel_w,
};

enum class Outcome : unsigned {
    alloc_failed,
    resolved_keep_sentinel,
    resolved_reset_sentinel,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_ebx();
    const std::uint32_t dev = memory.load32(Access::device_ptr_r, kD3dDeviceGlobalPtrAddr);
    const std::uint32_t page_idx = adapter.save_handle_and_page_index();
    const std::uint32_t page_slot_addr = dev + offsetof(D3dDeviceVisibilityState, page_table) + page_idx * 4u;
    const std::uint32_t existing = memory.load32(Access::page_entry_r, page_slot_addr);
    if (adapter.is_zero(existing)) {
        const std::uint32_t fresh = adapter.alloc_page();
        const bool alloc_ok = !adapter.is_zero(fresh);
        memory.store32(Access::page_entry_w, page_slot_addr, fresh);
        if (!alloc_ok) {
            adapter.epilog_failed();
            return Outcome::alloc_failed;
        }
    }
    const std::uint32_t page = memory.load32(Access::page_entry_reload_r, page_slot_addr);
    const std::uint8_t flags = memory.load8(Access::device_flags_r, dev + offsetof(D3dDeviceVisibilityState, state_flags));
    const std::uint32_t slot = adapter.compute_slot_ptr(page, flags);
    if (adapter.should_reset_sentinel()) {
        memory.store32(Access::slot_sentinel_w, slot + offsetof(VisibilityQuerySlot, status_sentinel), 0xffffffffu);
        adapter.epilog_resolved();
        return Outcome::resolved_reset_sentinel;
    }
    adapter.epilog_resolved();
    return Outcome::resolved_keep_sentinel;
}

} // namespace lens_query_resolve_visibility_query_slot
} // namespace halo2::native_lens_query_resolve_visibility_query_slot
