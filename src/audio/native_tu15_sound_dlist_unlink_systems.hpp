#pragma once
// Native TU1.5 sound intrusive doubly-linked list node unlink (383D40).
// Pure logic: if node->next != node, detaches node from its neighbors and
// resets node->prev = node->next = node.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_dlist_unlink {

inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct DListNode {
    std::uint32_t next;
    std::uint32_t prev;
};
static_assert(offsetof(DListNode, next) == 0x0u);
static_assert(offsetof(DListNode, prev) == 0x4u);

namespace sound_dlist_unlink {

enum class Access : unsigned {
    arg_node_read,
    node_next_check_read,
    node_prev_read,
    next_prev_write,
    node_prev_reload_read,
    node_next_reload_read,
    prev_next_write,
    node_prev_reset_write,
    node_next_reset_write,
};

enum class Outcome : unsigned {
    already_unlinked,
    unlinked_node,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t node = memory.load32(arg_node_read, frame.esp_off(4u));
    const std::uint32_t next = memory.load32(node_next_check_read, node + offsetof(DListNode, next));
    if (frame.is_self_linked(next, node)) {
        frame.finish(ret_pop_bytes);
        return Outcome::already_unlinked;
    }
    const std::uint32_t prev = memory.load32(node_prev_read, node + offsetof(DListNode, prev));
    memory.store32(next_prev_write, next + offsetof(DListNode, prev), prev);
    const std::uint32_t prev2 = memory.load32(node_prev_reload_read, node + offsetof(DListNode, prev));
    const std::uint32_t next2 = memory.load32(node_next_reload_read, node + offsetof(DListNode, next));
    memory.store32(prev_next_write, prev2 + offsetof(DListNode, next), next2);
    memory.store32(node_prev_reset_write, node + offsetof(DListNode, prev), node);
    memory.store32(node_next_reset_write, node + offsetof(DListNode, next), node);
    frame.finish(ret_pop_bytes);
    return Outcome::unlinked_node;
}

} // namespace sound_dlist_unlink
} // namespace halo2::native_sound_dlist_unlink
