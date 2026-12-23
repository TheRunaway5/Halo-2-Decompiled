#pragma once
// Pure domain logic for TU1.5 portal cluster bounding-box merge (175AD0).
// Iterates over all scene clusters (count at *(uint32*)0x4ECC18 + 0x9C). For
// every occupied bucket in bucket table ESI, walks pairs of portal nodes
// (nodeA, nodeB) in that cluster's bucket chain. Whenever the union 2D box
// area is at most (areaA + areaB) * (*(float*)0x449FD4), merges nodeA into
// nodeB by setting nodeA.merge_target = nodeB_idx, updating nodeB's minimum
// depth (+0x24) and union bounds (+0xC..+0x18).
#include <cstdint>

namespace halo2::native_light_portal_merge_cluster_bounds {

namespace globals {
inline constexpr std::uint32_t kLightWorldState = 0x4ecc18u;
inline constexpr std::uint32_t kMergeAreaScale = 0x449fd4u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x20u;
inline constexpr std::uint32_t kNodeStride = 0x6cu;
inline constexpr std::uint32_t kBucketHeadsOffset = 0x40u;
inline constexpr std::uint32_t kBucketNextOffset = 0x440u;

namespace light_portal_merge_cluster_bounds {
enum class Outcome : unsigned {
    zero_clusters,
    no_occupied_buckets,
    single_node_buckets_only,
    pairs_tested_no_merge,
    merged_nodes,
};

template<class Port>
Outcome merge_all(Port &port) {
    if (!port.prologue_and_check_cluster_count()) {
        port.epilogue_skip();
        return Outcome::zero_clusters;
    }
    bool saw_occupied = false;
    bool tested_pair = false;
    bool merged_any = false;
    for (;;) {
        if (port.load_cluster_bucket_head()) {
            saw_occupied = true;
            for (;;) {
                if (port.prepare_outer_node_and_has_successor()) {
                    tested_pair = true;
                    for (;;) {
                        if (port.test_and_maybe_merge_pair()) {
                            merged_any = true;
                            break;
                        }
                        if (!port.advance_inner_node()) {
                            break;
                        }
                    }
                    port.restore_outer_after_inner();
                }
                if (!port.advance_outer_node()) {
                    break;
                }
            }
        }
        if (!port.advance_cluster()) {
            break;
        }
    }
    port.epilogue_normal();
    if (!saw_occupied) return Outcome::no_occupied_buckets;
    if (!tested_pair) return Outcome::single_node_buckets_only;
    return merged_any ? Outcome::merged_nodes : Outcome::pairs_tested_no_merge;
}
} // namespace light_portal_merge_cluster_bounds

} // namespace halo2::native_light_portal_merge_cluster_bounds
