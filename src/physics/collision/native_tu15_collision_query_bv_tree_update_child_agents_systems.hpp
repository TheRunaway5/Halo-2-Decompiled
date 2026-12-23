#pragma once
// Pure native domain logic for Havok BV-tree updateChildAgents, 2F3DE0.
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_update_child_agents {

namespace globals {
inline constexpr std::uint32_t kInplaceUpdateFlag = 0x48cbb8u;
inline constexpr std::uint32_t kAllocatorPtr = 0x48c938u;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37e676u;
inline constexpr std::uint32_t kFrameBytes = 0x388u;
inline constexpr std::uint32_t kInplaceCapacityFlags = 0x80000080u;
inline constexpr std::uint32_t kCapacityMask = 0x7fffffffu;
inline constexpr std::uint32_t kEntryStride = 0xcu;
inline constexpr std::uint32_t kHeapAllocClassId = 0x12u;

inline constexpr std::uint32_t kComputeSweptAabbTarget = 0x2f3190u;
inline constexpr std::uint32_t kSortShapeKeysTarget = 0x2f33b0u;
inline constexpr std::uint32_t kReserveArrayTarget = 0x2e31e0u;
inline constexpr std::uint32_t kNullAgentTarget = 0x30bad0u;
inline constexpr std::uint32_t kInitTempArrayTarget = 0x2f3430u;
inline constexpr std::uint32_t kDestroyTempArrayTarget = 0x2f34d0u;

inline constexpr std::uint32_t kVtableQueryAabbOff = 0x30u;
inline constexpr std::uint32_t kVtableCleanupAgentOff = 0x14u;
inline constexpr std::uint32_t kVtableGetChildShapeOff = 0x34u;
inline constexpr std::uint32_t kVtableFilterEnabledOff = 0x0u;
inline constexpr std::uint32_t kVtableAllocOff = 0x10u;
inline constexpr std::uint32_t kVtableFreeOff = 0x14u;

struct collision_query_bv_tree_update_child_agents {
    enum class Outcome : unsigned {
        inplace_no_change,
        inplace_remove_and_insert,
        merge_empty_or_keep,
        merge_create_and_destroy,
        merge_realloc_entries,
        hits_heap_freed,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        b.prologue_and_query_aabb();
        const bool use_inplace = b.prepare_update_mode();
        bool changed = false;
        bool reallocated = false;
        if (use_inplace) {
            changed = b.run_inplace_update();
        } else {
            const auto merge_res = b.run_merge_update();
            changed = merge_res.changed;
            reallocated = merge_res.reallocated;
        }
        const bool hits_freed = b.cleanup_and_epilogue();
        if (hits_freed) return Outcome::hits_heap_freed;
        if (use_inplace) {
            return changed ? Outcome::inplace_remove_and_insert : Outcome::inplace_no_change;
        }
        if (reallocated) return Outcome::merge_realloc_entries;
        return changed ? Outcome::merge_create_and_destroy : Outcome::merge_empty_or_keep;
    }
};

} // namespace halo2::native_collision_query_bv_tree_update_child_agents
