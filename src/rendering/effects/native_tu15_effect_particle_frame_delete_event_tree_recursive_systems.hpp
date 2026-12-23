#pragma once
// Pure native domain logic for recursively deleting an effect event and its child events (177020).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_delete_event_tree_recursive {

inline constexpr std::uint32_t kEventsTablePtrAddr = 0x51df74u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kEventDatumStride = 0x54u;
inline constexpr std::uint32_t kEffectTagGroup = 0x65666665u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kClearParticlesTarget = 0x178290u;
inline constexpr std::uint32_t kUnlinkEventTarget = 0x177fa0u;
inline constexpr std::uint32_t kDeleteEventSelfTarget = 0x177020u;
inline constexpr std::uint32_t kClearEffectSlotTarget = 0x17ba10u;
inline constexpr std::uint32_t kFreeEventDatumTarget = 0x16e8a0u;

struct EventTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(EventTable, data_ptr) == 0x44u);

struct EventDatum {
    std::uint8_t pad_00[0x10u];
    std::int16_t tag_index;
    std::uint8_t pad_12[0x6u];
    std::uint32_t owner_effect_handle;
    std::uint8_t pad_1c[0x1cu];
    std::uint32_t next_sibling_handle;
    std::uint32_t prev_sibling_handle;
    std::uint32_t child_head_handle;
    std::uint32_t child_tail_handle;
};
static_assert(offsetof(EventDatum, tag_index) == 0x10u);
static_assert(offsetof(EventDatum, owner_effect_handle) == 0x18u);
static_assert(offsetof(EventDatum, next_sibling_handle) == 0x38u);
static_assert(offsetof(EventDatum, child_head_handle) == 0x40u);
static_assert(offsetof(EventDatum, child_tail_handle) == 0x44u);

struct TagInstance {
    std::uint32_t group_tag;
    std::uint32_t pad[3];
};
static_assert(sizeof(TagInstance) == 0x10u);

namespace effect_particle_frame_delete_event_tree_recursive {

enum class Access : unsigned {
    events_table_r,
    events_data_r,
    handle_arg_r,
    first_child_r,
    loop_events_table_r,
    loop_events_data_r,
    child_next_r,
    handle_arg_reload_r,
    owner_effect_r,
    tag_index_r,
    tag_instances_r,
    tag_group_r,
    free_events_table_r,
};

enum class Outcome : unsigned {
    leaf_no_owner,
    leaf_non_effect_tag,
    leaf_cleared_slot,
    recursive_deleted,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t tbl = memory.load32(Access::events_table_r, kEventsTablePtrAddr);
    const std::uint32_t data = memory.load32(Access::events_data_r, tbl + offsetof(EventTable, data_ptr));
    adapter.push_ebx_ebp();
    const std::uint32_t handle = memory.load32(Access::handle_arg_r, adapter.handle_arg_addr_pre_esi());
    adapter.push_esi_edi_and_clear_particles(handle, data);

    const std::uint32_t ev = adapter.event_ptr();
    std::uint32_t child_h = memory.load32(Access::first_child_r, ev + offsetof(EventDatum, child_head_handle));
    const bool has_children = adapter.begin_children_check(child_h, ev);
    if (has_children) {
        for (;;) {
            const std::uint32_t ltbl = memory.load32(Access::loop_events_table_r, kEventsTablePtrAddr);
            const std::uint32_t ldata = memory.load32(Access::loop_events_data_r, ltbl + offsetof(EventTable, data_ptr));
            const std::uint32_t child_ptr = adapter.compute_child_ptr(child_h, ldata);
            memory.load32(Access::child_next_r, child_ptr + offsetof(EventDatum, next_sibling_handle));
            adapter.unlink_and_delete_child();
            if (!adapter.continue_children(child_h)) {
                break;
            }
        }
        memory.load32(Access::handle_arg_reload_r, adapter.handle_arg_addr_full());
    }

    const std::uint32_t ev2 = adapter.event_ptr();
    const std::uint32_t owner_h = memory.load32(Access::owner_effect_r, ev2 + offsetof(EventDatum, owner_effect_handle));
    bool cleared_slot = false;
    bool had_owner = false;
    if (adapter.has_owner_effect(owner_h)) {
        had_owner = true;
        const std::uint16_t tag_idx = memory.load16(Access::tag_index_r, ev2 + offsetof(EventDatum, tag_index));
        const std::uint32_t tags = memory.load32(Access::tag_instances_r, kTagInstancesPtrAddr);
        const std::uint32_t tag_off = adapter.scale_tag_index(tag_idx);
        const std::uint32_t group = memory.load32(Access::tag_group_r, tags + tag_off + offsetof(TagInstance, group_tag));
        if (adapter.is_effect_tag(group)) {
            adapter.call_clear_effect_slot();
            cleared_slot = true;
        }
    }

    memory.load32(Access::free_events_table_r, kEventsTablePtrAddr);
    adapter.call_free_and_finish();

    if (has_children) return Outcome::recursive_deleted;
    if (!had_owner) return Outcome::leaf_no_owner;
    return cleared_slot ? Outcome::leaf_cleared_slot : Outcome::leaf_non_effect_tag;
}

} // namespace effect_particle_frame_delete_event_tree_recursive
} // namespace halo2::native_effect_particle_frame_delete_event_tree_recursive
