#pragma once
// Pure domain logic for TU1.5 Havok BV-tree agent getClosestPoints (2F4880).
// Updates active child agents via 0x2F36F0 (with callback 0x2F3140), then iterates
// each 12-byte child entry, extracting the child shape (vtable+0x34) and calling
// each child agent's virtual getClosestPoints (vtable+8), bracketed by RDTSC profiler tags.
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_closest_points {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cb88u;
inline constexpr std::uint32_t kProfilerTagMid = 0x41cb78u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41cabcu;
inline constexpr std::uint32_t kUpdateAgentsTarget = 0x2f36f0u;
inline constexpr std::uint32_t kUpdateCallbackFn = 0x2f3140u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x114u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kChildEntryStride = 0xcu;
inline constexpr std::uint32_t kVtableGetChildShapeOff = 0x34u;
inline constexpr std::uint32_t kVtableGetClosestPointsOff = 0x8u;

namespace collision_query_bv_tree_closest_points {
enum class Outcome : unsigned {
    empty_unprofiled,
    empty_profiled,
    dispatched_unprofiled,
    dispatched_profiled,
};

template<class Port>
Outcome run(Port &port) {
    const bool p0 = port.prologue_and_update_children();
    const bool has_children = port.prepare_child_loop();
    if (has_children) {
        port.dispatch_children();
    }
    const bool p1 = port.profile_end_and_epilogue();
    const bool prof = p0 || p1;
    if (has_children) {
        return prof ? Outcome::dispatched_profiled : Outcome::dispatched_unprofiled;
    }
    return prof ? Outcome::empty_profiled : Outcome::empty_unprofiled;
}
} // namespace collision_query_bv_tree_closest_points

} // namespace halo2::native_collision_query_bv_tree_closest_points
