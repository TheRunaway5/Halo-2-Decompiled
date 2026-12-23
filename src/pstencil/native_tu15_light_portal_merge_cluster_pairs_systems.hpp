#pragma once
// Pure domain logic for TU1.5 portal cluster visibility pair merge (135410).
// Performs a sorted two-pointer merge over two cluster visibility sets (set A
// in EBX, set B on stack). Whenever both sets share a cluster with positive
// sub-portal counts, iterates over matching portal layers and dispatches
// volume intersection collection via 135290.
#include <cstdint>

namespace halo2::native_light_portal_merge_cluster_pairs {

inline constexpr std::uint32_t kFrameBytes = 0x10u;
inline constexpr std::uint32_t kClusterCountOffset = 0xa6cu;
inline constexpr std::uint32_t kClusterRecordsOffset = 0xa6eu;
inline constexpr std::uint32_t kClusterRecordStride = 0x1au;
inline constexpr std::uint32_t kSortedIndicesOffset = 0x1770u;
inline constexpr std::uint32_t kCollectorOffset = 0x2a98u;
inline constexpr std::uint32_t kCollectorLimitOffset = 0x2adeu;
inline constexpr std::uint32_t kCollectIntersectionsTarget = 0x135290u;

namespace light_portal_merge_cluster_pairs {
enum class Outcome : unsigned {
    empty_set_a,
    empty_set_b,
    merged_no_matches,
    merged_with_skipped_match,
    merged_with_intersections,
};

template<class Port>
Outcome merge(Port &port) {
    if (!port.begin_merge()) {
        return Outcome::empty_set_a;
    }
    bool entered_loop = false;
    bool had_match = false;
    bool invoked_collect = false;
    while (port.has_more_in_set_b()) {
        entered_loop = true;
        const int cmp = port.compare_current_clusters();
        if (cmp > 0) {
            port.advance_a();
        } else if (cmp < 0) {
            port.advance_b();
        } else {
            had_match = true;
            if (port.process_matching_cluster()) {
                invoked_collect = true;
            }
            port.advance_both();
        }
        if (!port.has_more_in_set_a()) {
            break;
        }
    }
    port.end_merge();
    if (!entered_loop) return Outcome::empty_set_b;
    if (!had_match) return Outcome::merged_no_matches;
    return invoked_collect ? Outcome::merged_with_intersections : Outcome::merged_with_skipped_match;
}
} // namespace light_portal_merge_cluster_pairs

} // namespace halo2::native_light_portal_merge_cluster_pairs
