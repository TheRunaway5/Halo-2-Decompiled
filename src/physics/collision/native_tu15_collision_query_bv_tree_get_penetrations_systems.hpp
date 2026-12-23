#pragma once
// Pure native domain logic for Havok BV-tree getPenetrations, 2F4DE0.
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_get_penetrations {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cb88u;
inline constexpr std::uint32_t kProfilerTagMid = 0x41cb78u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41cabcu;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37e6abu;
inline constexpr std::uint32_t kFrameBytes = 0x3b0u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kInplaceCapacity = 0x80u;
inline constexpr std::uint32_t kDontDeallocateFlag = 0x80000000u;
inline constexpr std::uint32_t kCapacityMask = 0x7fffffffu;
inline constexpr std::uint32_t kHeapFreeClassId = 0x12u;

inline constexpr std::uint32_t kInitBoolTarget = 0x186ca0u;
inline constexpr std::uint32_t kReadBoolTarget = 0x186c90u;
inline constexpr std::uint32_t kInitAabbTarget = 0x176a10u;
inline constexpr std::uint32_t kComputeAabbTarget = 0x2f3210u;
inline constexpr std::uint32_t kGetContainerTarget = 0x186c00u;
inline constexpr std::uint32_t kCheckEarlyExitTarget = 0x1d6590u;
inline constexpr std::uint32_t kGetAllocatorTarget = 0x46210u;

inline constexpr std::uint32_t kVtableQueryAabbOff = 0x30u;
inline constexpr std::uint32_t kVtableGetTypeOff = 0x14u;
inline constexpr std::uint32_t kVtableFilterEnabledOff = 0x0u;
inline constexpr std::uint32_t kVtableGetChildShapeOff = 0x34u;
inline constexpr std::uint32_t kVtableHeapFreeOff = 0x14u;
inline constexpr std::uint32_t kPenetrationsTableOff = 0x118cu;

struct collision_query_bv_tree_get_penetrations {
    enum class Outcome : unsigned {
        empty_hits,
        filtered_out,
        dispatched_complete,
        dispatched_early_exit,
        dispatched_heap_freed,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        b.prologue_and_query_aabb();
        b.prepare_hit_loop();
        bool any_hit = false;
        bool any_dispatched = false;
        bool early_exit = false;
        while (b.has_next_hit()) {
            any_hit = true;
            if (b.filter_current_hit()) {
                any_dispatched = true;
                if (b.dispatch_hit_and_check_early_exit()) {
                    early_exit = true;
                    break;
                }
            }
            b.advance_hit_cursor();
        }
        const bool heap_freed = b.finish_and_epilogue();
        if (heap_freed) return Outcome::dispatched_heap_freed;
        if (!any_hit) return Outcome::empty_hits;
        if (!any_dispatched) return Outcome::filtered_out;
        if (early_exit) return Outcome::dispatched_early_exit;
        return Outcome::dispatched_complete;
    }
};

} // namespace halo2::native_collision_query_bv_tree_get_penetrations
