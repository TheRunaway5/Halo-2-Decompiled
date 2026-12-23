#pragma once
// Pure domain logic for TU1.5 portal visibility node chain search (1761B0).
// Walks an intrusive singly-linked list of 0x6C-byte portal visibility nodes
// (head in AX, target 16-bit key in DX, pool base in ESI) until the key matches
// or the sentinel (-1) is reached.
#include <cstdint>

namespace halo2::native_light_portal_node_find {

inline constexpr std::uint32_t kSentinel = 0xffffu;
inline constexpr std::uint32_t kNodeStride = 0x6cu;
inline constexpr std::uint32_t kNodesOffset = 0x4u;
inline constexpr std::uint32_t kKeyOffset = 0xau;
inline constexpr std::uint32_t kNextOffset = 0x4u;

namespace light_portal_node_find {
enum class Outcome : unsigned {
    empty_list,
    found_first,
    found_after_walk,
    not_found_after_walk,
};

template<class Port>
Outcome find(Port &port) {
    if (port.is_sentinel()) return Outcome::empty_list;
    unsigned steps = 0u;
    for (;;) {
        if (port.check_node_key()) {
            return steps == 0u ? Outcome::found_first : Outcome::found_after_walk;
        }
        ++steps;
        if (port.advance_next_and_test_sentinel()) {
            return Outcome::not_found_after_walk;
        }
    }
}
} // namespace light_portal_node_find

} // namespace halo2::native_light_portal_node_find
