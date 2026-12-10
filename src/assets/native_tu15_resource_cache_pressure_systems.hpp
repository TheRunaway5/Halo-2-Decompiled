#pragma once
// Native TU1.5 resource cache allocation under pressure (125FB0).
// Attempts allocation via 0x13FE50; on failure (-1) with eviction permitted,
// temporarily clears the eviction filter callback, runs up to 3 rounds of
// advancing cache age (+0x38, resetting via 0x13FD10 at INT32_MAX), clearing
// 8 LRU watermarks (+0x44..+0x60 = INT32_MAX), and retrying 0x13FE50, then
// restores the eviction callbacks (+0x20 = 0x126400, +0x24 = 0x1263C0) (RET 8).
#include <cstddef>
#include <cstdint>

namespace halo2::native_resource_cache_pressure {

inline constexpr std::uint32_t cache_manager_global = 0x4f0424u;
inline constexpr std::uint32_t invalid_alloc = 0xffffffffu;
inline constexpr std::uint32_t max_age_limit = 0x7fffffffu;
inline constexpr std::uint32_t max_retry_rounds = 3u;
inline constexpr std::uint32_t watermark_count = 8u;

inline constexpr std::uint32_t evict_callback_pc = 0x126400u;
inline constexpr std::uint32_t evictable_filter_pc = 0x1263c0u;
inline constexpr std::uint32_t cache_alloc_target = 0x13fe50u;
inline constexpr std::uint32_t cache_age_reset_target = 0x13fd10u;

struct ResourceRequestLayout {
    std::uint32_t header;     // +0x00
    std::uint32_t byte_size;  // +0x04
};
static_assert(offsetof(ResourceRequestLayout, byte_size) == 0x4u);

struct ResourceCacheManagerLayout {
    std::byte pad_00[0x20];
    std::uint32_t evict_cb;       // +0x20
    std::uint32_t filter_cb;      // +0x24
    std::byte pad_28[0x10];
    std::uint32_t age_counter;    // +0x38
    std::byte pad_3c[0x8];
    std::uint32_t watermarks[8];  // +0x44..+0x60
};
static_assert(offsetof(ResourceCacheManagerLayout, evict_cb) == 0x20u);
static_assert(offsetof(ResourceCacheManagerLayout, filter_cb) == 0x24u);
static_assert(offsetof(ResourceCacheManagerLayout, age_counter) == 0x38u);
static_assert(offsetof(ResourceCacheManagerLayout, watermarks) == 0x44u);
static_assert(offsetof(ResourceCacheManagerLayout, watermarks) + 7u * 4u == 0x60u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct resource_cache_pressure {
    enum class Access : unsigned {
        cache_ptr_initial,
        request_ptr_arg,
        request_size_initial,
        allow_evict_arg,
        cache_ptr_evict_start,
        evict_cb_set,
        filter_cb_clear,
        cache_age_read,
        cache_age_write,
        watermark_0,
        watermark_1,
        watermark_2,
        watermark_3,
        watermark_4,
        watermark_5,
        watermark_6,
        watermark_7,
        request_size_retry,
        cache_ptr_retry_reload,
        evict_cb_restore,
        filter_cb_restore,
    };

    enum class Outcome : unsigned {
        allocated_immediately,
        failed_no_evict,
        allocated_after_evict,
        exhausted_retries,
    };

    struct Kept {
        std::uint32_t extra_arg;
        std::uint32_t request_ptr;
        std::uint32_t cache_ptr;
        std::uint32_t retries_left;
    };

    template<class Memory, class Frame>
    static Outcome allocate(Memory &memory, Frame &frame, std::uint32_t extra_arg) {
        using enum Access;

        const std::uint32_t cache0 = memory.load32(cache_ptr_initial, cache_manager_global);
        frame.push_ebp();
        const std::uint32_t req = memory.load32(request_ptr_arg, frame.request_arg_addr());
        const std::uint32_t size0 =
            memory.load32(request_size_initial, at(req, offsetof(ResourceRequestLayout, byte_size)));

        Kept kept{extra_arg, req, cache0, 0u};
        const std::uint32_t alloc0 = frame.call_initial_alloc(size0, cache0, kept);
        if (!frame.is_invalid_alloc(alloc0)) {
            frame.close_fast();
            return Outcome::allocated_immediately;
        }

        const std::uint32_t allow = memory.load8(allow_evict_arg, frame.allow_evict_arg_addr());
        if (!frame.test_byte_nonzero(allow)) {
            frame.close_fast();
            return Outcome::failed_no_evict;
        }

        frame.push_esi();
        kept.cache_ptr = memory.load32(cache_ptr_evict_start, cache_manager_global);
        frame.push_edi();
        memory.store32(evict_cb_set, at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, evict_cb)),
                       evict_callback_pc);
        memory.store32(filter_cb_clear, at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, filter_cb)), 0u);
        kept.retries_left = frame.init_retries();

        constexpr Access wm_sites[watermark_count]{
            watermark_0, watermark_1, watermark_2, watermark_3,
            watermark_4, watermark_5, watermark_6, watermark_7,
        };

        bool succeeded = false;
        while (frame.test_positive(kept.retries_left)) {
            const std::uint32_t age = memory.load32(
                cache_age_read, at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, age_counter)));
            if (frame.is_max_age(age)) {
                frame.mark_age_overflow_reset();
                frame.call_age_reset(kept);
            } else {
                frame.mark_age_incremented();
                const std::uint32_t next_age = frame.inc_age(age);
                memory.store32(cache_age_write,
                               at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, age_counter)), next_age);
            }

            const std::uint32_t wm_val = frame.set_edx_max_age();
            for (std::uint32_t i = 0u; i < watermark_count; ++i) {
                memory.store32(wm_sites[i],
                               at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, watermarks) + i * 4u), wm_val);
            }

            const std::uint32_t retry_size =
                memory.load32(request_size_retry, at(kept.request_ptr, offsetof(ResourceRequestLayout, byte_size)));
            const std::uint32_t retry_alloc = frame.call_retry_alloc(retry_size, kept);
            kept.cache_ptr = memory.load32(cache_ptr_retry_reload, cache_manager_global);
            kept.retries_left = frame.dec_retries(kept.retries_left);
            if (!frame.is_invalid_alloc(retry_alloc)) {
                succeeded = true;
                break;
            }
        }

        frame.pop_edi();
        memory.store32(evict_cb_restore, at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, evict_cb)),
                       evict_callback_pc);
        memory.store32(filter_cb_restore, at(kept.cache_ptr, offsetof(ResourceCacheManagerLayout, filter_cb)),
                       evictable_filter_pc);
        frame.pop_esi();
        frame.close_fast();
        return succeeded ? Outcome::allocated_after_evict : Outcome::exhausted_retries;
    }
};

} // namespace halo2::native_resource_cache_pressure
