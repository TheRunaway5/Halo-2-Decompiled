#pragma once
// Pure domain logic for TU1.5 portal cluster volume emit & link (175D40).
// Looks up or allocates a cluster entry in the visibility set (max 128 clusters),
// then walks all portal nodes in the cluster's bucket chain: for each unmerged
// node (merge_target == -1), allocates a 0x108-byte volume slot (max 512),
// invokes 166C90 to build its frustum volume, and links the volume into the
// cluster's per-layer range. Returns true on completion, false on overflow.
#include <cstdint>

namespace halo2::native_light_portal_emit_cluster_volumes {

namespace globals {
inline constexpr std::uint32_t kLightWorldState = 0x4ecc18u;
inline constexpr std::uint32_t kBuildFrustumVolumeTarget = 0x166c90u;
} // namespace globals

inline constexpr std::uint32_t kClusterCountOffset = 0xa6cu;
inline constexpr std::uint32_t kClusterRecordsOffset = 0xa6eu;
inline constexpr std::uint32_t kClusterRecordStride = 0x1au;
inline constexpr std::uint32_t kSortedIndicesOffset = 0x1770u;
inline constexpr std::uint32_t kVolumeCountOffset = 0x1970u;
inline constexpr std::uint32_t kVolumesOffset = 0x1974u;
inline constexpr std::uint32_t kVolumeStride = 0x108u;
inline constexpr std::uint32_t kNodeStride = 0x6cu;
inline constexpr std::uint32_t kPortalRecStride = 0x1bcu;
inline constexpr std::uint32_t kMaxClusters = 0x80u;
inline constexpr std::uint32_t kMaxVolumes = 0x200u;

namespace light_portal_emit_cluster_volumes {
enum class Outcome : unsigned {
    cluster_table_full,
    volume_table_full,
    completed_existing_cluster,
    completed_new_cluster_with_emit,
    completed_with_merged_or_rejected,
};

template<class Port>
Outcome emit(Port &port) {
    const int cluster_init = port.resolve_or_allocate_cluster();
    if (cluster_init < 0) {
        return Outcome::cluster_table_full;
    }
    const bool is_new_cluster = (cluster_init == 1);
    bool emitted_any = false;
    bool skipped_or_rejected = false;
    port.begin_node_loop();
    for (;;) {
        if (port.volume_table_at_capacity()) {
            port.finish_volume_full();
            return Outcome::volume_table_full;
        }
        const int node_res = port.process_current_node();
        if (node_res == 1) emitted_any = true;
        else skipped_or_rejected = true;
        if (!port.advance_bucket_chain()) {
            break;
        }
    }
    port.finish_success();
    if (is_new_cluster && emitted_any && !skipped_or_rejected) {
        return Outcome::completed_new_cluster_with_emit;
    }
    return skipped_or_rejected ? Outcome::completed_with_merged_or_rejected : Outcome::completed_existing_cluster;
}
} // namespace light_portal_emit_cluster_volumes

} // namespace halo2::native_light_portal_emit_cluster_volumes
