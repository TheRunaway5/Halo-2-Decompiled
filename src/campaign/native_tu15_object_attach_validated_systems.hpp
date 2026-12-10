#pragma once
// Pure game logic for validated object attachment wrapper, 10FFD0.
// Checks non-null parent/child handles, ensures child is unattached, blocks
// already-held item types (weapon/equipment/garbage), and forwards to 0xBAF10.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_attach_validated {

inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint8_t item_type_bitmask = 0x1cu; // bits 2,3,4
inline constexpr std::uint8_t item_attached_flag_mask = 0x1u;
inline constexpr std::uint32_t attach_to_marker_target = 0xbaf10u;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

struct ObjectHeaderTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(ObjectHeaderTable, entries_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved_00[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct ObjectRecord {
    std::uint8_t reserved_00[0x14];
    std::uint32_t parent_handle;
    std::uint8_t reserved_18[0x92];
    std::uint8_t object_type;
    std::uint8_t reserved_ab[0x81];
    std::uint8_t item_flags;
};
static_assert(offsetof(ObjectRecord, parent_handle) == 0x14u);
static_assert(offsetof(ObjectRecord, object_type) == 0xaau);
static_assert(offsetof(ObjectRecord, item_flags) == 0x12cu);

namespace object_attach_validated {

enum class Access : unsigned {
    table_ptr_read,
    table_data_read,
    header_object_read,
    parent_handle_read,
    object_type_read,
    item_flags_read,
    arg_child_marker_read,
    arg_parent_marker_read,
};

enum class Outcome : unsigned {
    invalid_parent_return,
    invalid_child_return,
    already_attached_return,
    item_flag_blocked_return,
    attached_non_item,
    attached_item,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t parent = frame.parent_handle();
    if (frame.is_invalid_handle(parent)) {
        frame.finish();
        return Outcome::invalid_parent_return;
    }

    const std::uint32_t child = frame.child_handle();
    if (frame.is_invalid_handle(child)) {
        frame.finish();
        return Outcome::invalid_child_return;
    }

    const std::uint32_t table_ptr = memory.load32(table_ptr_read, object_header_table_global);
    const std::uint32_t entries_base = memory.load32(
        table_data_read, table_ptr + offsetof(ObjectHeaderTable, entries_ptr));
    const std::uint32_t scaled_idx = frame.compute_entry_index_x3(child);
    const std::uint32_t child_obj = memory.load32(
        header_object_read, entries_base + scaled_idx * 4u + offsetof(ObjectHeaderEntry, object_ptr));

    const std::uint32_t existing_parent = memory.load32(
        parent_handle_read, child_obj + offsetof(ObjectRecord, parent_handle));
    if (!frame.is_invalid_handle(existing_parent)) {
        frame.finish();
        return Outcome::already_attached_return;
    }

    const std::uint8_t obj_type = memory.load8(
        object_type_read, child_obj + offsetof(ObjectRecord, object_type));
    const bool is_item = frame.test_is_item_type(obj_type);
    if (is_item) {
        const std::uint8_t item_flags = memory.load8(
            item_flags_read, child_obj + offsetof(ObjectRecord, item_flags));
        if (frame.is_item_blocked(item_flags)) {
            frame.finish();
            return Outcome::item_flag_blocked_return;
        }
    }

    const std::uint32_t child_marker = memory.load32(arg_child_marker_read, frame.esp_off(4u));
    frame.push_child_and_marker(child, child_marker);
    const std::uint32_t parent_marker = memory.load32(arg_parent_marker_read, frame.esp_off(0x10u));
    frame.push_parent_and_call(parent, parent_marker, attach_to_marker_target);
    frame.finish();
    return is_item ? Outcome::attached_item : Outcome::attached_non_item;
}

} // namespace object_attach_validated
} // namespace halo2::native_object_attach_validated
