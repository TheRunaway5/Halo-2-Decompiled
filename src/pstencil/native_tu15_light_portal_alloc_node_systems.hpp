#pragma once
// Pure domain logic for TU1.5 portal visibility node allocator (175A10).
// Allocates a 0x6C-byte portal node from pool EAX, initializes sentinel links
// and metadata, copies a 16-byte header from source state EBX+0xA0, appends
// the source polygon vertices from EBX+0x19C into pool's vertex arena (+0x6C08),
// zeroes the trailing 64-byte bitset/mask block, and returns the allocated index.
#include <cstdint>

namespace halo2::native_light_portal_alloc_node {

inline constexpr std::uint32_t kNodeStride = 0x6cu;
inline constexpr std::uint32_t kNodesBaseOffset = 0x4u;
inline constexpr std::uint32_t kVertexCountPoolOffset = 0x6c04u;
inline constexpr std::uint32_t kVertexArenaOffset = 0x6c08u;
inline constexpr std::uint32_t kSrcHeaderOffset = 0xa0u;
inline constexpr std::uint32_t kSrcVertCountOffset = 0x198u;
inline constexpr std::uint32_t kSrcVertsOffset = 0x19cu;
inline constexpr std::uint32_t kZeroDwordCount = 0x10u;

namespace light_portal_alloc_node {
enum class Outcome : unsigned {
    empty_vertices,
    with_vertices,
};

template<class Port>
Outcome allocate(Port &port) {
    port.init_node_header();
    const bool has_verts = port.copy_polygon_vertices();
    port.zero_trailing_state_and_finish();
    return has_verts ? Outcome::with_vertices : Outcome::empty_vertices;
}
} // namespace light_portal_alloc_node

} // namespace halo2::native_light_portal_alloc_node
