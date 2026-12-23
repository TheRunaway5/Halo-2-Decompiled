#pragma once
// Pure domain logic for TU1.5 portal visibility volume set builder (175F90).
// Allocates a 0x20CBC-byte working frame (__chkstk 0x32A660), copies input
// portal records into the output volume set when src != dst+4, initializes
// cluster maps and bitsets, runs portal seed allocation (175A10), bucket insert
// (176990), BFS expansion (1756A0), cluster box merge (175AD0), and volume
// emission (175F00) for each input portal, and sorts the resulting cluster
// index array via quicksort (140910 with comparator 176240).
#include <cstdint>

namespace halo2::native_light_portal_build_visibility_set {

namespace globals {
inline constexpr std::uint32_t kLightWorldState = 0x4ecc18u;
inline constexpr std::uint32_t kDefaultDepthFloat = 0x46a0dcu;
inline constexpr std::uint32_t kClusterCompareFn = 0x176240u;
inline constexpr std::uint32_t kChkstkTarget = 0x32a660u;
inline constexpr std::uint32_t kQuicksortTarget = 0x140910u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x20cbcu;
inline constexpr std::uint32_t kPortalRecStride = 0x1bcu;
inline constexpr std::uint32_t kAllocNodeTarget = 0x175a10u;
inline constexpr std::uint32_t kBucketInsertTarget = 0x176990u;
inline constexpr std::uint32_t kExpandBfsTarget = 0x1756a0u;
inline constexpr std::uint32_t kMergeBoundsTarget = 0x175ad0u;
inline constexpr std::uint32_t kTraverseNodesTarget = 0x175f00u;

namespace light_portal_build_visibility_set {
enum class Outcome : unsigned {
    invalid_start_cluster_inplace,
    invalid_start_cluster_copied,
    zero_portals_copied,
    built_inplace,
    built_copied,
};

template<class Port>
Outcome build(Port &port) {
    const bool copied = port.prologue_and_copy_portals();
    if (!port.has_valid_start_cluster()) {
        port.sort_clusters_and_epilogue();
        return copied ? Outcome::invalid_start_cluster_copied : Outcome::invalid_start_cluster_inplace;
    }
    if (!port.init_cluster_map_and_check_portals()) {
        port.sort_clusters_and_epilogue();
        return Outcome::zero_portals_copied;
    }
    bool first = true;
    for (;;) {
        if (!first) port.reload_loop_world_state();
        first = false;
        port.process_single_portal();
        if (!port.advance_portal_index()) {
            break;
        }
    }
    port.reload_out_set_after_loop();
    port.sort_clusters_and_epilogue();
    return copied ? Outcome::built_copied : Outcome::built_inplace;
}
} // namespace light_portal_build_visibility_set

} // namespace halo2::native_light_portal_build_visibility_set
