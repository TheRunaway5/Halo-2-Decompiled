#pragma once
// Pure native logic for DirectSound intrusive doubly-linked list node move (0x003886F2).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_list_move_node {

struct IntrusiveListNode {
    std::uint32_t flink;
    std::uint32_t blink;
};
static_assert(offsetof(IntrusiveListNode, flink) == 0x0u);
static_assert(offsetof(IntrusiveListNode, blink) == 0x4u);

namespace sound_sdk_list_move_node {

enum class Access : unsigned {
    arg_node_r,
    node_flink1_r,
    node_blink1_r,
    next_blink_w,
    node_blink2_r,
    node_flink2_r,
    prev_flink_w,
    arg_head_r,
    node_flink_w,
    head_blink_r,
    node_blink_w,
    head_blink_w,
    node_blink3_r,
    tail_flink_w,
};

enum class Outcome : unsigned {
    moved,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t esp = control.esp();
    const std::uint32_t node = memory.load32(Access::arg_node_r, esp + 8u);
    const std::uint32_t next1 = memory.load32(Access::node_flink1_r, node + std::uint32_t(offsetof(IntrusiveListNode, flink)));
    const std::uint32_t prev1 = memory.load32(Access::node_blink1_r, node + std::uint32_t(offsetof(IntrusiveListNode, blink)));
    memory.store32(Access::next_blink_w, next1 + std::uint32_t(offsetof(IntrusiveListNode, blink)), prev1);
    const std::uint32_t prev2 = memory.load32(Access::node_blink2_r, node + std::uint32_t(offsetof(IntrusiveListNode, blink)));
    const std::uint32_t next2 = memory.load32(Access::node_flink2_r, node + std::uint32_t(offsetof(IntrusiveListNode, flink)));
    memory.store32(Access::prev_flink_w, prev2 + std::uint32_t(offsetof(IntrusiveListNode, flink)), next2);
    const std::uint32_t head = memory.load32(Access::arg_head_r, esp + 4u);
    memory.store32(Access::node_flink_w, node + std::uint32_t(offsetof(IntrusiveListNode, flink)), head);
    const std::uint32_t tail = memory.load32(Access::head_blink_r, head + std::uint32_t(offsetof(IntrusiveListNode, blink)));
    memory.store32(Access::node_blink_w, node + std::uint32_t(offsetof(IntrusiveListNode, blink)), tail);
    memory.store32(Access::head_blink_w, head + std::uint32_t(offsetof(IntrusiveListNode, blink)), node);
    const std::uint32_t tail2 = memory.load32(Access::node_blink3_r, node + std::uint32_t(offsetof(IntrusiveListNode, blink)));
    memory.store32(Access::tail_flink_w, tail2 + std::uint32_t(offsetof(IntrusiveListNode, flink)), node);
    control.finish();
    return Outcome::moved;
}

} // namespace sound_sdk_list_move_node
} // namespace halo2::native_sound_sdk_list_move_node
