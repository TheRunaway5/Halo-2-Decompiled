#pragma once
// Native TU1.5 geometry cache per-frame advance pass (130890).
// Increments (or rebases at INT32_MAX) the cache age counter, resets the 8
// per-bucket oldest-age sentinels, drains pending geometry loads, and tail-calls
// the pressure-flush check (130F90).
#include <cstddef>
#include <cstdint>

namespace halo2::native_geom_cache_frame_advance {

inline constexpr std::uint32_t kCacheTablePtrAddr = 0x4f2d6cu;
inline constexpr std::uint32_t kMaxAgeSentinel = 0x7fffffffu;
inline constexpr std::uint32_t kBucketSentinelCount = 8u;
inline constexpr std::uint32_t kRebaseAgesTarget = 0x13fd10u;
inline constexpr std::uint32_t kDrainPendingTarget = 0x130720u;
inline constexpr std::uint32_t kPressureFlushTarget = 0x130f90u;

struct GeomCacheTable {
    std::byte pad0[0x38];
    std::uint32_t current_age;
    std::byte pad1[0x8];
    std::uint32_t bucket_min_age[kBucketSentinelCount];
};
static_assert(offsetof(GeomCacheTable, current_age) == 0x38u);
static_assert(offsetof(GeomCacheTable, bucket_min_age) == 0x44u);

struct geom_cache_frame_advance {
    enum class Access : unsigned {
        cache_table_ptr_read,
        age_counter_read,
        age_counter_write,
        bucket_min_age_0_write,
        bucket_min_age_1_write,
        bucket_min_age_2_write,
        bucket_min_age_3_write,
        bucket_min_age_4_write,
        bucket_min_age_5_write,
        bucket_min_age_6_write,
        bucket_min_age_7_write,
    };

    enum class Outcome : unsigned {
        cache_uninitialized,
        age_incremented_tail_dispatched,
        age_rebased_tail_dispatched,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue();
        const std::uint32_t table = memory.load32(Access::cache_table_ptr_read, kCacheTablePtrAddr);
        if (!abi.is_table_present(table)) {
            abi.finish_uninitialized();
            return Outcome::cache_uninitialized;
        }
        const std::uint32_t age = memory.load32(Access::age_counter_read, table + offsetof(GeomCacheTable, current_age));
        bool rebased = false;
        if (abi.is_age_saturated(age, kMaxAgeSentinel)) {
            abi.rebase_ages(table, kRebaseAgesTarget);
            rebased = true;
        } else {
            const std::uint32_t next_age = abi.increment_age(age);
            memory.store32(Access::age_counter_write, table + offsetof(GeomCacheTable, current_age), next_age);
        }
        const std::uint32_t buckets = abi.prepare_bucket_reset(table, offsetof(GeomCacheTable, bucket_min_age), kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_0_write, buckets + 0x00u, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_1_write, buckets + 0x04u, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_2_write, buckets + 0x08u, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_3_write, buckets + 0x0cu, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_4_write, buckets + 0x10u, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_5_write, buckets + 0x14u, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_6_write, buckets + 0x18u, kMaxAgeSentinel);
        memory.store32(Access::bucket_min_age_7_write, buckets + 0x1cu, kMaxAgeSentinel);
        abi.drain_pending_loads(kDrainPendingTarget);
        const Outcome out = rebased ? Outcome::age_rebased_tail_dispatched : Outcome::age_incremented_tail_dispatched;
        abi.tail_pressure_flush(kPressureFlushTarget, out);
        return out;
    }
};

} // namespace halo2::native_geom_cache_frame_advance
