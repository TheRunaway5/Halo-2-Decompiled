#pragma once
// Native TU1.5 geometry cache pending load drain pass (130720).
// Drains up to 5 queued geometry cache load requests from the pending-load datum
// table when active and the async I/O queue has at most 25 pending requests.
#include <cstddef>
#include <cstdint>

namespace halo2::native_geom_cache_drain_pending_loads {

inline constexpr std::uint32_t kPendingLoadTablePtrAddr = 0x4f2d60u;
inline constexpr std::uint32_t kAsyncQueueCountAddr = 0x4ef1c0u;
inline constexpr std::uint32_t kMaxAsyncQueueCount = 0x19u;
inline constexpr std::uint32_t kBatchLimit = 0x5u;
inline constexpr std::uint32_t kSubmitPriority = 0x6u;
inline constexpr std::uint8_t kClearQueuedMask = 0xfbu;
inline constexpr std::uint32_t kSentinelIndex = 0xffffffffu;
inline constexpr std::uint32_t kStackFrameSize = 0x10u;
inline constexpr std::uint32_t kSavedIndexStackOff = 0x1cu;

inline constexpr std::uint32_t kDatumNextTarget = 0x16ea60u;
inline constexpr std::uint32_t kSubmitLoadTarget = 0x130980u;
inline constexpr std::uint32_t kDatumDeleteTarget = 0x16e8a0u;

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

struct geom_cache_drain_pending_loads {
    enum class Access : unsigned {
        pending_table_ptr_read,
        table_active_read,
        async_queue_count_read,
        table_stride_read,
        table_data_read,
        entry_salt_read,
        saved_index_write,
        entry_block_for_submit_read,
        entry_block_after_submit_read,
        block_flags_read,
        pending_table_reload_read,
        block_flags_write,
        saved_index_read,
    };

    enum class Outcome : unsigned {
        table_inactive,
        queue_busy,
        drained_empty,
        drained_items,
        batch_limit_reached,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue(kStackFrameSize);
        const std::uint32_t table = memory.load32(Access::pending_table_ptr_read, kPendingLoadTablePtrAddr);
        const std::uint8_t active = memory.load8(Access::table_active_read, table + offsetof(PendingLoadDatumTable, active));
        if (!abi.is_active(active)) {
            abi.finish_early(kStackFrameSize);
            return Outcome::table_inactive;
        }
        const std::uint32_t qcount = memory.load32(Access::async_queue_count_read, kAsyncQueueCountAddr);
        if (abi.is_queue_busy(qcount, kMaxAsyncQueueCount)) {
            abi.finish_early(kStackFrameSize);
            return Outcome::queue_busy;
        }
        abi.enter_drain_loop();
        bool drained_any = false;
        for (;;) {
            const std::uint32_t idx = abi.next_pending_index(table, kDatumNextTarget);
            if (abi.is_sentinel_index(idx, kSentinelIndex)) {
                abi.finish_full(kStackFrameSize);
                return drained_any ? Outcome::drained_items : Outcome::drained_empty;
            }
            const std::uint32_t stride = memory.load32(Access::table_stride_read, table + offsetof(PendingLoadDatumTable, element_size));
            const std::uint32_t data = memory.load32(Access::table_data_read, table + offsetof(PendingLoadDatumTable, data_ptr));
            const std::uint32_t entry = abi.compute_entry_ptr(stride, idx, data);
            const std::uint16_t salt = memory.load16(Access::entry_salt_read, entry + offsetof(PendingLoadEntry, salt));
            const std::uint32_t handle = abi.compose_handle(salt, idx);
            const bool at_limit = abi.compare_batch_limit(kBatchLimit);
            memory.store32(Access::saved_index_write, abi.esp_val() + kSavedIndexStackOff, idx);
            if (at_limit) {
                abi.finish_full(kStackFrameSize);
                return Outcome::batch_limit_reached;
            }
            const std::uint32_t block = memory.load32(Access::entry_block_for_submit_read, entry + offsetof(PendingLoadEntry, block_ptr));
            abi.submit_load(block, kSubmitPriority, kSubmitLoadTarget);
            const std::uint32_t entry_now = abi.esi_val();
            const std::uint32_t block2 = memory.load32(Access::entry_block_after_submit_read, entry_now + offsetof(PendingLoadEntry, block_ptr));
            const std::uint8_t flags = memory.load8(Access::block_flags_read, block2 + offsetof(GeomBlockState, flags));
            const std::uint32_t table2 = memory.load32(Access::pending_table_reload_read, kPendingLoadTablePtrAddr);
            const std::uint32_t flags_addr = abi.advance_flags_ptr(block2, offsetof(GeomBlockState, flags));
            const std::uint8_t next_flags = abi.clear_queued_bit(flags, kClearQueuedMask);
            abi.set_handle_for_delete(handle);
            memory.store8(Access::block_flags_write, flags_addr, next_flags);
            abi.delete_pending_entry(table2, kDatumDeleteTarget);
            const std::uint32_t saved_idx = memory.load32(Access::saved_index_read, abi.esp_val() + kSavedIndexStackOff);
            abi.advance_loop(saved_idx);
            drained_any = true;
        }
    }
};

} // namespace halo2::native_geom_cache_drain_pending_loads
