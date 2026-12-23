#pragma once
// Pure native domain logic for unlinking an event node from a doubly-linked handle list (177FA0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_unlink_event_list_node {

inline constexpr std::uint32_t kEventsTablePtrAddr = 0x51df74u;
inline constexpr std::uint32_t kEventDatumStride = 0x54u;
inline constexpr std::uint32_t kStrideDivisorMagic = 0x30c30c31u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;

struct EventTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(EventTable, data_ptr) == 0x44u);

struct EventDatum {
    std::uint16_t salt;
    std::uint8_t pad_02[0x36u];
    std::uint32_t next_handle;
    std::uint32_t prev_handle;
};
static_assert(offsetof(EventDatum, salt) == 0x0u);
static_assert(offsetof(EventDatum, next_handle) == 0x38u);
static_assert(offsetof(EventDatum, prev_handle) == 0x3cu);

namespace effect_particle_frame_unlink_event_list_node {

enum class Access : unsigned {
    table_ptr_r,
    data_ptr_r,
    node_salt_r,
    node_next_r,
    node_prev_for_next_r,
    next_prev_w,
    node_prev_r,
    data_ptr_again_r,
    node_next_for_prev_r,
    prev_next_w,
    head_handle_r,
    head_next_r,
    head_handle_w,
    tail_ptr_arg_r,
    tail_handle_r,
    tail_prev_r,
    tail_handle_w,
    clear_next_w,
    clear_prev_w,
};

enum class Outcome : unsigned {
    sole_node,
    head_only,
    tail_only,
    middle_node,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t node = adapter.node_ptr();
    const std::uint32_t table = memory.load32(Access::table_ptr_r, kEventsTablePtrAddr);
    const std::uint32_t data = memory.load32(Access::data_ptr_r, table + offsetof(EventTable, data_ptr));
    const std::uint32_t slot_idx = adapter.compute_node_index(node, data);
    const std::uint16_t salt = memory.load16(Access::node_salt_r, node + offsetof(EventDatum, salt));
    const std::uint32_t node_handle = adapter.pack_handle(slot_idx, salt);

    const std::uint32_t next_h = memory.load32(Access::node_next_r, node + offsetof(EventDatum, next_handle));
    const bool has_next = adapter.has_valid_next(next_h);
    if (has_next) {
        const std::uint32_t prev_h = memory.load32(Access::node_prev_for_next_r, node + offsetof(EventDatum, prev_handle));
        const std::uint32_t next_off = adapter.scale_handle_index(next_h);
        memory.store32(Access::next_prev_w, data + next_off + offsetof(EventDatum, prev_handle), prev_h);
        adapter.restore_sentinel();
    }

    const std::uint32_t prev_h = memory.load32(Access::node_prev_r, node + offsetof(EventDatum, prev_handle));
    const bool has_prev = adapter.has_valid_prev(prev_h);
    if (has_prev) {
        const std::uint32_t data2 = memory.load32(Access::data_ptr_again_r, table + offsetof(EventTable, data_ptr));
        const std::uint32_t next_h2 = memory.load32(Access::node_next_for_prev_r, node + offsetof(EventDatum, next_handle));
        const std::uint32_t prev_off = adapter.scale_handle_index(prev_h);
        memory.store32(Access::prev_next_w, data2 + prev_off + offsetof(EventDatum, next_handle), next_h2);
    }

    const std::uint32_t head_ptr = adapter.head_ptr();
    const std::uint32_t cur_head = memory.load32(Access::head_handle_r, head_ptr);
    if (adapter.matches_handle(cur_head, node_handle)) {
        const std::uint32_t replacement = memory.load32(Access::head_next_r, node + offsetof(EventDatum, next_handle));
        memory.store32(Access::head_handle_w, head_ptr, replacement);
    }

    const std::uint32_t tail_ptr = memory.load32(Access::tail_ptr_arg_r, adapter.tail_ptr_arg_addr());
    const std::uint32_t cur_tail = memory.load32(Access::tail_handle_r, tail_ptr);
    if (adapter.matches_handle(cur_tail, node_handle)) {
        const std::uint32_t replacement = memory.load32(Access::tail_prev_r, node + offsetof(EventDatum, prev_handle));
        memory.store32(Access::tail_handle_w, tail_ptr, replacement);
    }

    adapter.pop_edi_esi();
    memory.store32(Access::clear_next_w, node + offsetof(EventDatum, next_handle), kInvalidHandle);
    memory.store32(Access::clear_prev_w, node + offsetof(EventDatum, prev_handle), kInvalidHandle);
    adapter.finish();

    if (has_prev && has_next) return Outcome::middle_node;
    if (has_next) return Outcome::head_only;
    if (has_prev) return Outcome::tail_only;
    return Outcome::sole_node;
}

} // namespace effect_particle_frame_unlink_event_list_node
} // namespace halo2::native_effect_particle_frame_unlink_event_list_node
