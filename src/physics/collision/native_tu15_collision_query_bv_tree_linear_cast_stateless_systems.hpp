#pragma once
// Pure domain logic for TU1.5 Havok stateless BV-tree linearCast (2F4690).
// Computes swept AABB via 2F3190, queries overlapping child shape keys into an
// inplace hkArray (capacity 128, optional heap fallback), filters each key, and
// dispatches linearCast via dispatcher table +0x318C.
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_linear_cast_stateless {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cb88u;
inline constexpr std::uint32_t kProfilerTagMid = 0x41cb78u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41cabcu;
inline constexpr std::uint32_t kAllocatorPtr = 0x48c938u;
} // namespace globals

inline constexpr std::uint32_t kComputeSweptAabbTarget = 0x2f3190u;
inline constexpr std::uint32_t kSehHandler = 0x37e68bu;
inline constexpr std::uint32_t kFrameBytes = 0x358u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kInplaceCapacityFlags = 0x80000080u;
inline constexpr std::uint32_t kCapacityMask = 0x7fffffffu;
inline constexpr std::uint32_t kHeapFreeClassId = 0x12u;
inline constexpr std::uint32_t kLinearCastTableOff = 0x318cu;
inline constexpr std::uint32_t kVtableQueryAabbOff = 0x30u;
inline constexpr std::uint32_t kVtableGetTypeOff = 0x14u;
inline constexpr std::uint32_t kVtableFilterEnabledOff = 0x0u;
inline constexpr std::uint32_t kVtableGetChildShapeOff = 0x34u;
inline constexpr std::uint32_t kVtableHeapFreeOff = 0x14u;

namespace collision_query_bv_tree_linear_cast_stateless {
enum class Outcome : unsigned {
    empty_hits,
    filtered_out,
    dispatched_inplace,
    dispatched_heap_freed,
};

template<class Port>
Outcome run(Port &port) {
    port.prologue_and_query_aabb();
    bool any_dispatched = false;
    bool had_hits = false;
    if (port.prepare_hit_loop()) {
        had_hits = true;
        for (;;) {
            if (port.filter_current_hit()) {
                port.dispatch_child_cast();
                any_dispatched = true;
            }
            if (!port.advance_hit_loop()) break;
        }
    }
    const bool freed_heap = port.finish_and_epilogue();
    if (!had_hits) return Outcome::empty_hits;
    if (!any_dispatched) return Outcome::filtered_out;
    return freed_heap ? Outcome::dispatched_heap_freed : Outcome::dispatched_inplace;
}
} // namespace collision_query_bv_tree_linear_cast_stateless

} // namespace halo2::native_collision_query_bv_tree_linear_cast_stateless
