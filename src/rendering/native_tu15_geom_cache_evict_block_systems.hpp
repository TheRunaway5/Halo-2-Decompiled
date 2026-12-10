#pragma once
// Native TU1.5 geometry cache block eviction routine (130DA0).
// Evicts a geometry cache block datum: ages out its cache entry if stamped with
// the current frame age, loops while pending async I/O holds it (recounting the
// async queue under mutex and releasing vertex buffers), resets its backpointer
// and cache handle, and deletes the block datum.
#include <cstddef>
#include <cstdint>

namespace halo2::native_geom_cache_evict_block {

inline constexpr std::uint32_t kBlockTablePtrAddr = 0x4f2d5cu;
inline constexpr std::uint32_t kCacheTablePtrAddr = 0x4f2d6cu;
inline constexpr std::uint32_t kCacheMemoryBaseAddr = 0x4f2d64u;
inline constexpr std::uint32_t kAsyncMutexAddr = 0x4ecc2cu;
inline constexpr std::uint32_t kAsyncQueueHeadAddr = 0x4ef1bcu;
inline constexpr std::uint32_t kAsyncQueueCountAddr = 0x4ef1c0u;

inline constexpr std::uint32_t kDatumIndexMask = 0xffffu;
inline constexpr std::uint32_t kBlockEntryStride = 12u;
inline constexpr std::uint32_t kCacheEntryShift = 3u; // (idx * 3) << 3 == idx * 24
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kInfiniteTimeout = 0xffffffffu;
inline constexpr std::uint32_t kArgStackOffAfterEsi = 0x8u;
inline constexpr std::uint32_t kArgStackOffFull = 0x10u;

inline constexpr std::uint32_t kWaitMutexTarget = 0x2e0478u;
inline constexpr std::uint32_t kReleaseMutexTarget = 0x2e0342u;
inline constexpr std::uint32_t kDatumDeleteTarget = 0x16e8a0u;
inline constexpr std::uint32_t kIsBlockBusyTarget = 0x130d20u;
inline constexpr std::uint32_t kReleaseVertexBuffersTarget = 0x22a810u;

struct DatumTable {
    std::byte pad0[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct GeomBlockEntry {
    std::byte pad0[0x8];
    std::uint32_t resource_header_ptr;
};
static_assert(offsetof(GeomBlockEntry, resource_header_ptr) == 0x8u);
static_assert(sizeof(GeomBlockEntry) == kBlockEntryStride);

struct GeomCacheTable {
    std::byte pad0[0x34];
    std::uint32_t page_shift;
    std::uint32_t current_age;
    std::byte pad1[0x28];
    std::uint32_t entry_datum_table_ptr;
};
static_assert(offsetof(GeomCacheTable, page_shift) == 0x34u);
static_assert(offsetof(GeomCacheTable, current_age) == 0x38u);
static_assert(offsetof(GeomCacheTable, entry_datum_table_ptr) == 0x64u);

struct GeomCacheEntry {
    std::byte pad0[0x8];
    std::uint32_t page_index;
    std::byte pad1[0x8];
    std::uint32_t last_used_age;
};
static_assert(offsetof(GeomCacheEntry, page_index) == 0x8u);
static_assert(offsetof(GeomCacheEntry, last_used_age) == 0x14u);
static_assert(sizeof(GeomCacheEntry) == 0x18u);

struct AsyncQueueNode {
    std::byte pad0[0x3c];
    std::uint32_t next_ptr;
};
static_assert(offsetof(AsyncQueueNode, next_ptr) == 0x3cu);

struct GeomResourceHeader {
    std::byte pad0[0x1c];
    std::int16_t backptr_offset;
    std::uint8_t has_vertex_buffers;
    std::uint8_t pad1;
    std::uint32_t cache_handle;
};
static_assert(offsetof(GeomResourceHeader, backptr_offset) == 0x1cu);
static_assert(offsetof(GeomResourceHeader, has_vertex_buffers) == 0x1eu);
static_assert(offsetof(GeomResourceHeader, cache_handle) == 0x20u);

struct geom_cache_evict_block {
    enum class Access : unsigned {
        block_table_ptr_read,
        block_table_data_read,
        arg_handle_read,
        entry_header_init_read,
        cache_table_ptr_read,
        cache_entry_table_read,
        cache_entry_data_read,
        cache_current_age_read,
        cache_entry_age_read,
        cache_entry_age_write,
        async_mutex_lock_read,
        async_queue_head_read,
        async_queue_next_read,
        async_mutex_unlock_read,
        async_queue_count_write,
        loop_header_read,
        loop_has_vb_read,
        loop_cache_table_read,
        loop_cache_entry_table_read,
        loop_page_shift_read,
        loop_cache_entry_data_read,
        loop_page_index_read,
        loop_cache_base_read,
        loop_arg_handle_read,
        post_loop_arg_handle_read,
        final_header_read,
        final_has_vb_read,
        header_backptr_off_read,
        backptr_lo_write,
        backptr_hi_write,
        clear_vb_header_read,
        clear_has_vb_write,
        invalidate_header_read,
        invalidate_handle_write,
        delete_block_table_read,
    };

    enum class Outcome : unsigned {
        no_resource_header,
        evicted_idle_no_vb,
        evicted_idle_cleared_vb,
        evicted_waited_with_vb_release,
        evicted_waited_no_vb,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t btable = memory.load32(Access::block_table_ptr_read, kBlockTablePtrAddr);
        const std::uint32_t bdata = memory.load32(Access::block_table_data_read, btable + offsetof(DatumTable, data_ptr));
        abi.push_esi();
        const std::uint32_t handle = memory.load32(Access::arg_handle_read, abi.esp_val() + kArgStackOffAfterEsi);
        const std::uint32_t entry = abi.compute_block_entry(handle, kDatumIndexMask, bdata);
        const std::uint32_t header = memory.load32(Access::entry_header_init_read, entry + offsetof(GeomBlockEntry, resource_header_ptr));
        if (!abi.is_nonzero32(header)) {
            const std::uint32_t del_table = memory.load32(Access::delete_block_table_read, kBlockTablePtrAddr);
            abi.delete_block_and_finish(del_table, kDatumDeleteTarget);
            return Outcome::no_resource_header;
        }
        const std::uint32_t ctable = memory.load32(Access::cache_table_ptr_read, kCacheTablePtrAddr);
        abi.push_ebp_and_mul3();
        const std::uint32_t cetable = memory.load32(Access::cache_entry_table_read, ctable + offsetof(GeomCacheTable, entry_datum_table_ptr));
        const std::uint32_t cedata = memory.load32(Access::cache_entry_data_read, cetable + offsetof(DatumTable, data_ptr));
        const std::uint32_t cur_age = memory.load32(Access::cache_current_age_read, ctable + offsetof(GeomCacheTable, current_age));
        const std::uint32_t age_addr = abi.compute_cache_age_addr(cedata, kCacheEntryShift, offsetof(GeomCacheEntry, last_used_age));
        const std::uint32_t entry_age = memory.load32(Access::cache_entry_age_read, age_addr);
        if (abi.is_equal32(entry_age, cur_age)) {
            const std::uint32_t dec_age = abi.decrement_age(cur_age);
            memory.store32(Access::cache_entry_age_write, age_addr, dec_age);
        }
        bool busy = abi.check_block_busy_initial(handle, kIsBlockBusyTarget);
        bool waited = false;
        bool released_vb_in_wait = false;
        if (busy) {
            waited = true;
            for (;;) {
                const std::uint32_t mtx_lock = memory.load32(Access::async_mutex_lock_read, kAsyncMutexAddr);
                abi.lock_async_mutex(mtx_lock, kInfiniteTimeout, kWaitMutexTarget);
                std::uint32_t node = memory.load32(Access::async_queue_head_read, kAsyncQueueHeadAddr);
                if (abi.is_nonzero32(node)) {
                    for (;;) {
                        node = memory.load32(Access::async_queue_next_read, node + offsetof(AsyncQueueNode, next_ptr));
                        if (!abi.inc_count_and_continue(node)) break;
                    }
                }
                const std::uint32_t mtx_unlock = memory.load32(Access::async_mutex_unlock_read, kAsyncMutexAddr);
                abi.unlock_async_mutex(mtx_unlock, kReleaseMutexTarget);
                memory.store32(Access::async_queue_count_write, kAsyncQueueCountAddr, abi.esi_val());

                const std::uint32_t hdr = memory.load32(Access::loop_header_read, entry + offsetof(GeomBlockEntry, resource_header_ptr));
                const std::uint8_t has_vb = memory.load8(Access::loop_has_vb_read, hdr + offsetof(GeomResourceHeader, has_vertex_buffers));
                if (abi.is_nonzero8(has_vb)) {
                    const std::uint32_t ct = memory.load32(Access::loop_cache_table_read, kCacheTablePtrAddr);
                    const std::uint32_t cet = memory.load32(Access::loop_cache_entry_table_read, ct + offsetof(GeomCacheTable, entry_datum_table_ptr));
                    const std::uint32_t pshift = memory.load32(Access::loop_page_shift_read, ct + offsetof(GeomCacheTable, page_shift));
                    abi.set_esi(hdr);
                    const std::uint32_t ced = memory.load32(Access::loop_cache_entry_data_read, cet + offsetof(DatumTable, data_ptr));
                    const std::uint32_t pidx = memory.load32(Access::loop_page_index_read, ced + abi.ebp_val() + offsetof(GeomCacheEntry, page_index));
                    const std::uint32_t shifted = abi.shift_page_offset(pidx, pshift);
                    const std::uint32_t base = memory.load32(Access::loop_cache_base_read, kCacheMemoryBaseAddr);
                    abi.add_cache_base_and_release_vb(shifted, base, kReleaseVertexBuffersTarget);
                    released_vb_in_wait = true;
                }
                const std::uint32_t loop_h = memory.load32(Access::loop_arg_handle_read, abi.esp_val() + kArgStackOffFull);
                if (!abi.check_block_busy_loop(loop_h, kIsBlockBusyTarget)) break;
            }
            (void)memory.load32(Access::post_loop_arg_handle_read, abi.esp_val() + kArgStackOffFull);
        }
        const std::uint32_t final_hdr = memory.load32(Access::final_header_read, entry + offsetof(GeomBlockEntry, resource_header_ptr));
        const std::uint8_t final_has_vb = memory.load8(Access::final_has_vb_read, final_hdr + offsetof(GeomResourceHeader, has_vertex_buffers));
        const bool had_final_vb = abi.test_final_vb_and_pop_ebp(final_has_vb);
        if (had_final_vb) {
            const std::uint16_t bp_off = memory.load16(Access::header_backptr_off_read, final_hdr + offsetof(GeomResourceHeader, backptr_offset));
            const std::uint32_t bp_addr = abi.compute_backptr_addr(bp_off, final_hdr);
            memory.store32(Access::backptr_lo_write, bp_addr + 0x0u, 0u);
            memory.store32(Access::backptr_hi_write, bp_addr + 0x4u, 0u);
            const std::uint32_t clr_hdr = memory.load32(Access::clear_vb_header_read, entry + offsetof(GeomBlockEntry, resource_header_ptr));
            memory.store8(Access::clear_has_vb_write, clr_hdr + offsetof(GeomResourceHeader, has_vertex_buffers), 0u);
        }
        const std::uint32_t inv_hdr = memory.load32(Access::invalidate_header_read, entry + offsetof(GeomBlockEntry, resource_header_ptr));
        memory.store32(Access::invalidate_handle_write, inv_hdr + offsetof(GeomResourceHeader, cache_handle), kInvalidHandle);
        const std::uint32_t del_table = memory.load32(Access::delete_block_table_read, kBlockTablePtrAddr);
        abi.delete_block_and_finish(del_table, kDatumDeleteTarget);
        if (waited) {
            return released_vb_in_wait ? Outcome::evicted_waited_with_vb_release : Outcome::evicted_waited_no_vb;
        }
        return had_final_vb ? Outcome::evicted_idle_cleared_vb : Outcome::evicted_idle_no_vb;
    }
};

} // namespace halo2::native_geom_cache_evict_block
