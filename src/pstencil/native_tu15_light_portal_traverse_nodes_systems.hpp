#pragma once
// Pure domain logic for TU1.5 portal cluster node traverse & callback (175F00).
// Iterates over all portal nodes in pool EBX (count at +0, 0x6C-byte nodes
// with cluster key at pool + 0xC + i*0x6C). For each node whose bucket head
// in bucket table EDI equals its own node index, invokes 175D40; stops early
// if 175D40 returns false.
#include <cstdint>

namespace halo2::native_light_portal_traverse_nodes {

inline constexpr std::uint32_t kNodeStride = 0x6cu;
inline constexpr std::uint32_t kFirstKeyOffset = 0xcu;
inline constexpr std::uint32_t kBucketHeadsOffset = 0x40u;
inline constexpr std::uint32_t kNodeCallbackTarget = 0x175d40u;

namespace light_portal_traverse_nodes {
enum class Outcome : unsigned {
    empty_pool,
    completed_no_callbacks,
    completed_with_callbacks,
    stopped_by_callback,
};

template<class Port>
Outcome traverse(Port &port) {
    if (!port.begin_iteration()) {
        return Outcome::empty_pool;
    }
    bool invoked_any = false;
    bool stopped = false;
    for (;;) {
        if (port.node_is_bucket_head()) {
            invoked_any = true;
            if (!port.invoke_node_callback()) {
                stopped = true;
                break;
            }
        }
        if (!port.advance_node()) {
            break;
        }
    }
    port.end_iteration();
    if (stopped) return Outcome::stopped_by_callback;
    return invoked_any ? Outcome::completed_with_callbacks : Outcome::completed_no_callbacks;
}
} // namespace light_portal_traverse_nodes

} // namespace halo2::native_light_portal_traverse_nodes
