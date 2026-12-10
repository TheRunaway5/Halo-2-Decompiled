#pragma once
// Native TU1.5 geometry cache full flush pass (130BD0).
// Synchronizes GPU pushbuffer fence, purges the cache table, and clears any
// queued pending-load entries and their queued flag bits.
#include <cstddef>
#include <cstdint>

namespace halo2::native_geom_cache_flush_all {

inline constexpr std::uint32_t kCacheTablePtrAddr = 0x4f2d6cu;
inline constexpr std::uint32_t kD3dDevicePtrAddr = 0x411568u;
inline constexpr std::uint32_t kPendingLoadTablePtrAddr = 0x4f2d60u;
inline constexpr std::uint32_t kSentinelIndex = 0xffffffffu;
inline constexpr std::uint8_t kClearQueuedMask = 0xfbu;

inline constexpr std::uint32_t kGpuSyncTarget = 0x404d10u;
inline constexpr std::uint32_t kCachePurgeTarget = 0x13fd90u;
inline constexpr std::uint32_t kDatumNextTarget = 0x16ea60u;
inline constexpr std::uint32_t kDatumDeleteTarget = 0x16e8a0u;

struct D3dDevice {
    std::byte pad0[0x934];
    std::uint32_t pushbuffer_state_ptr;
};
static_assert(offsetof(D3dDevice, pushbuffer_state_ptr) == 0x934u);

struct D3dPushbufferState {
    std::byte pad0[0x3240];
    std::uint32_t put_offset;
    std::uint32_t get_offset;
    std::byte pad1[0x3fd4b8];
    std::uint32_t idle_poke_reg;
};
static_assert(offsetof(D3dPushbufferState, put_offset) == 0x3240u);
static_assert(offsetof(D3dPushbufferState, get_offset) == 0x3244u);
static_assert(offsetof(D3dPushbufferState, idle_poke_reg) == 0x400700u);

struct PendingLoadDatumTable {
    std::byte pad0[0x24];
    std::uint32_t element_size;
    std::byte pad1[0x1];
    std::uint8_t active;
    std::byte pad2[0x1a];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PendingLoadDatumTable, element_size) == 0x24u);
static_assert(offsetof(PendingLoadDatumTable, active) == 0x29u);
static_assert(offsetof(PendingLoadDatumTable, data_ptr) == 0x44u);

struct PendingLoadEntry {
    std::uint16_t salt;
    std::uint16_t pad;
    std::uint32_t block_ptr;
};
static_assert(offsetof(PendingLoadEntry, salt) == 0x0u);
static_assert(offsetof(PendingLoadEntry, block_ptr) == 0x4u);

struct GeomBlockState {
    std::byte pad0[0x1f];
    std::uint8_t flags;
};
static_assert(offsetof(GeomBlockState, flags) == 0x1fu);

struct geom_cache_flush_all {
    enum class Access : unsigned {
        cache_table_ptr_read,
        d3d_device_ptr_read,
        pushbuffer_state_ptr_read,
        pushbuffer_put_read,
        pushbuffer_get_read,
        pushbuffer_idle_poke_read,
        pending_table_ptr_read,
        pending_active_read,
        pending_stride_read,
        pending_data_read,
        entry_salt_read,
        entry_block_read,
    };

    enum class Outcome : unsigned {
        cache_uninitialized,
        flushed_pending_inactive,
        flushed_pending_empty_fence_busy,
        flushed_pending_empty_fence_idle,
        flushed_pending_cleared,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue();
        const std::uint32_t table = memory.load32(Access::cache_table_ptr_read, kCacheTablePtrAddr);
        if (!abi.is_nonzero(table)) {
            abi.finish_no_edi();
            return Outcome::cache_uninitialized;
        }
        (void)memory.load32(Access::d3d_device_ptr_read, kD3dDevicePtrAddr);
        abi.sync_gpu(kGpuSyncTarget);
        const std::uint32_t device = abi.edx_val();
        const std::uint32_t pb = memory.load32(Access::pushbuffer_state_ptr_read, device + offsetof(D3dDevice, pushbuffer_state_ptr));
        const std::uint32_t put = memory.load32(Access::pushbuffer_put_read, pb + offsetof(D3dPushbufferState, put_offset));
        const std::uint32_t get = memory.load32(Access::pushbuffer_get_read, pb + offsetof(D3dPushbufferState, get_offset));
        bool fence_idle = false;
        if (abi.is_fence_idle(put, get)) {
            (void)memory.load32(Access::pushbuffer_idle_poke_read, pb + offsetof(D3dPushbufferState, idle_poke_reg));
            fence_idle = true;
        }
        abi.purge_cache_table(table, kCachePurgeTarget);
        const std::uint32_t pending = memory.load32(Access::pending_table_ptr_read, kPendingLoadTablePtrAddr);
        const std::uint8_t active = memory.load8(Access::pending_active_read, pending + offsetof(PendingLoadDatumTable, active));
        if (!abi.is_pending_active(active)) {
            abi.finish_no_edi();
            return Outcome::flushed_pending_inactive;
        }
        abi.begin_pending_clear();
        bool cleared_any = false;
        for (;;) {
            const std::uint32_t idx = abi.next_pending_index(pending, kDatumNextTarget);
            if (abi.is_sentinel(idx, kSentinelIndex)) {
                abi.finish_with_edi();
                if (cleared_any) return Outcome::flushed_pending_cleared;
                return fence_idle ? Outcome::flushed_pending_empty_fence_idle
                                  : Outcome::flushed_pending_empty_fence_busy;
            }
            const std::uint32_t stride = memory.load32(Access::pending_stride_read, pending + offsetof(PendingLoadDatumTable, element_size));
            const std::uint32_t data = memory.load32(Access::pending_data_read, pending + offsetof(PendingLoadDatumTable, data_ptr));
            const std::uint32_t entry = abi.compute_entry_ptr(stride, idx, data);
            const std::uint16_t salt = memory.load16(Access::entry_salt_read, entry + offsetof(PendingLoadEntry, salt));
            const std::uint32_t block = memory.load32(Access::entry_block_read, entry + offsetof(PendingLoadEntry, block_ptr));
            const std::uint32_t flags_addr = abi.prepare_clear_entry(salt, idx, block, offsetof(GeomBlockState, flags));
            abi.clear_queued_bit_rmw(flags_addr, kClearQueuedMask);
            abi.delete_pending_entry(pending, kDatumDeleteTarget);
            cleared_any = true;
        }
    }
};

} // namespace halo2::native_geom_cache_flush_all
