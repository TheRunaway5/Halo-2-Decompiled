#pragma once
// Pure domain logic for TU1.5 portal visibility graph BFS expansion (1756A0).
// Pops visibility nodes from a 256-entry ring queue, projects every outgoing
// cluster portal via 1763B0, filters by visited/active masks, side orientation,
// cycle detection (1761B0), and 2D AABB overlap, allocates a child node, clips
// the portal polygon via 1761E0, expands bounds via 121FB0, inserts into the
// cluster bucket (176990), and enqueues via 1769F0. Returns false if node,
// vertex, view-portal, or queue capacity overflow occurred.
#include <cstdint>

namespace halo2::native_light_portal_expand_bfs {

namespace globals {
inline constexpr std::uint32_t kLightWorldState = 0x4ecc18u;
inline constexpr std::uint32_t kActivePortalBitset = 0x505e7cu;
inline constexpr std::uint32_t kEmptyBoundsPtr = 0x474d3cu;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x30u;
inline constexpr std::uint32_t kQueueCapacity = 0x100u;
inline constexpr std::uint32_t kNodeStride = 0x6cu;
inline constexpr std::uint32_t kClusterStride = 0xb0u;
inline constexpr std::uint32_t kMaxNodes = 0x100u;
inline constexpr std::uint32_t kMaxArenaVertices = 0x1400u;
inline constexpr std::uint32_t kReserveVertices = 0x40u;

inline constexpr std::uint32_t kProjectViewPortalTarget = 0x1763b0u;
inline constexpr std::uint32_t kFindNodeTarget = 0x1761b0u;
inline constexpr std::uint32_t kClipPolygonTarget = 0x1761e0u;
inline constexpr std::uint32_t kExpandBoundsTarget = 0x121fb0u;
inline constexpr std::uint32_t kBucketInsertTarget = 0x176990u;
inline constexpr std::uint32_t kQueuePushTarget = 0x1769f0u;

namespace light_portal_expand_bfs {
enum class Outcome : unsigned {
    empty_queue,
    completed_clean,
    portal_clip_rejected,
    overflow_node_or_verts,
    overflow_view_or_queue,
};

template<class Port>
Outcome expand(Port &port) {
    if (!port.prologue_and_check_queue_nonempty()) {
        port.epilogue_empty();
        return Outcome::empty_queue;
    }
    bool saw_clip_reject = false;
    bool saw_node_or_vert_overflow = false;
    bool saw_view_or_queue_overflow = false;
    for (;;) {
        if (port.dequeue_node_and_has_portals()) {
            bool first_portal = true;
            for (;;) {
                if (!first_portal) port.reload_parent_node();
                first_portal = false;
                const int step = port.process_cluster_portal();
                if (step == 1) saw_clip_reject = true;
                else if (step == 2) saw_node_or_vert_overflow = true;
                else if (step == 3) saw_view_or_queue_overflow = true;
                if (!port.advance_cluster_portal()) {
                    break;
                }
            }
            port.reload_queue_after_cluster();
        }
        if (!port.has_more_queued_nodes()) {
            break;
        }
    }
    port.finalize_and_epilogue();
    if (saw_view_or_queue_overflow) return Outcome::overflow_view_or_queue;
    if (saw_node_or_vert_overflow) return Outcome::overflow_node_or_verts;
    if (saw_clip_reject) return Outcome::portal_clip_rejected;
    return Outcome::completed_clean;
}
} // namespace light_portal_expand_bfs

} // namespace halo2::native_light_portal_expand_bfs
