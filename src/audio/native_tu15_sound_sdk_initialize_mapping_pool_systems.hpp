#pragma once
// Pure native logic for DirectSound SGE mapping pool initialization (0x0038A37C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_initialize_mapping_pool {

inline constexpr std::uint32_t kAllocTagDsda = 0x61645344u;
inline constexpr std::uint32_t kAllocTrackedTarget = 0x387a32u;
inline constexpr std::uint32_t kInsertMappingEntryTarget = 0x38a2ddu;
inline constexpr std::uint32_t kEntryStride = 0x14u;

struct SgeMappingPoolInit {
    std::uint32_t vtable;
    std::uint32_t active_head;
    std::uint32_t active_tail;
    std::uint32_t free_head;
    std::uint32_t free_tail;
    std::uint32_t entries_buf_ptr;
    std::uint32_t largest_free_ptr;
    std::uint32_t free_counter_ptr;
};
static_assert(offsetof(SgeMappingPoolInit, entries_buf_ptr) == 0x14u);
static_assert(offsetof(SgeMappingPoolInit, largest_free_ptr) == 0x18u);
static_assert(offsetof(SgeMappingPoolInit, free_counter_ptr) == 0x1cu);

namespace sound_sdk_initialize_mapping_pool {

enum class Access : unsigned {
    arg_pages_r,
    counter_ptr_r,
    counter_val_w,
    entries_buf_w,
    arg_pages_pass_r,
    largest_free_w,
    offset_init_w,
    entries_buf_loop_r,
    offset_add_r,
    offset_inc_rmw_r,
    offset_inc_rmw_w,
    node_flink_w,
    free_tail_r,
    node_blink_w,
    free_tail_w,
    node_blink_reload_r,
    prev_tail_flink_w,
};

enum class Outcome : unsigned {
    oom_alloc,
    initialized_zero_extra,
    initialized_with_free_nodes,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog();
    const std::uint32_t pages = memory.load16(Access::arg_pages_r, ebp + 8u);
    const std::uint32_t pool = control.capture_pool();
    const std::uint32_t ctr_ptr = memory.load32(Access::counter_ptr_r, pool + std::uint32_t(offsetof(SgeMappingPoolInit, free_counter_ptr)));
    memory.store32(Access::counter_val_w, ctr_ptr, pages);

    const std::uint32_t buf = control.call_alloc_entries(pages);
    const bool oom = control.ptr_to_hresult(buf);
    memory.store32(Access::entries_buf_w, pool + std::uint32_t(offsetof(SgeMappingPoolInit, entries_buf_ptr)), buf);
    if (oom) {
        control.finish();
        return Outcome::oom_alloc;
    }

    control.push_active_head(pool + 4u);
    const std::uint32_t raw_pages = memory.load32(Access::arg_pages_pass_r, ebp + 8u);
    const std::uint32_t first_entry = control.call_insert_initial(pool, raw_pages, buf);
    memory.store32(Access::largest_free_w, pool + std::uint32_t(offsetof(SgeMappingPoolInit, largest_free_ptr)), first_entry);

    if (!control.has_extra_nodes(pages)) {
        control.finish();
        return Outcome::initialized_zero_extra;
    }

    const std::uint32_t free_head = control.set_free_head(pool + 0xcu);
    memory.store32(Access::offset_init_w, ebp + 8u, kEntryStride);
    control.init_remaining_counter(pages);
    for (;;) {
        const std::uint32_t base = memory.load32(Access::entries_buf_loop_r, pool + std::uint32_t(offsetof(SgeMappingPoolInit, entries_buf_ptr)));
        const std::uint32_t off = memory.load32(Access::offset_add_r, ebp + 8u);
        const std::uint32_t node = control.add_node_addr(base, off);
        const std::uint32_t cur_off = memory.load32(Access::offset_inc_rmw_r, ebp + 8u);
        memory.store32(Access::offset_inc_rmw_w, ebp + 8u, control.add_stride(cur_off));
        const bool last = control.dec_remaining();
        memory.store32(Access::node_flink_w, node, free_head);
        const std::uint32_t tail = memory.load32(Access::free_tail_r, free_head + 4u);
        memory.store32(Access::node_blink_w, node + 4u, tail);
        memory.store32(Access::free_tail_w, free_head + 4u, node);
        const std::uint32_t prev = memory.load32(Access::node_blink_reload_r, node + 4u);
        memory.store32(Access::prev_tail_flink_w, prev, node);
        if (last) break;
    }
    control.finish();
    return Outcome::initialized_with_free_nodes;
}

} // namespace sound_sdk_initialize_mapping_pool
} // namespace halo2::native_sound_sdk_initialize_mapping_pool
