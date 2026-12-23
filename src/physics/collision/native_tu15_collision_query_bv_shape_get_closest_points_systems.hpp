#pragma once
// Pure domain logic for TU1.5 Havok bounding-volume shape getClosestPoints (2F1590).
// First tests outer bounding-volume overlap via dispatcher table +0x118C with a local
// hkFlagCdBodyPairCollector (0x41CA8C). If hit, dispatches inner child shape closest-points
// via dispatcher table +0x218C, bracketed by RDTSC profiler markers.
#include <cstdint>

namespace halo2::native_collision_query_bv_shape_get_closest_points {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cac8u;
inline constexpr std::uint32_t kProfilerTagHit = 0x41cac0u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41cabcu;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37e428u;
inline constexpr std::uint32_t kFrameBytes = 0x18u;
inline constexpr std::uint32_t kCleanupBytes = 0x24u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kFlagCollectorVtable = 0x41ca8cu;
inline constexpr std::uint32_t kPenetrationsTableOff = 0x118cu;
inline constexpr std::uint32_t kClosestPointsTableOff = 0x218cu;
inline constexpr std::uint32_t kVtableGetTypeOff = 0x14u;

namespace collision_query_bv_shape_get_closest_points {
enum class Outcome : unsigned {
    bv_miss_unprofiled,
    bv_miss_profiled,
    bv_hit_unprofiled,
    bv_hit_profiled,
};

template<class Port>
Outcome run(Port &port) {
    const bool p0 = port.prologue_and_profile_begin();
    const bool hit = port.test_outer_bv();
    bool p1 = false;
    if (hit) {
        p1 = port.dispatch_inner_closest_points();
    }
    const bool p2 = port.profile_end_and_epilogue();
    const bool prof = p0 || p1 || p2;
    if (hit) {
        return prof ? Outcome::bv_hit_profiled : Outcome::bv_hit_unprofiled;
    }
    return prof ? Outcome::bv_miss_profiled : Outcome::bv_miss_unprofiled;
}
} // namespace collision_query_bv_shape_get_closest_points

} // namespace halo2::native_collision_query_bv_shape_get_closest_points
