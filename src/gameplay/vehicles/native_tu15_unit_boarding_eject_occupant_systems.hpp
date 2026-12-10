#pragma once
// Pure game logic for unit boarding occupant eject, D3470.
// Resolves the boarding unit's parent vehicle and seat definition, queries the
// target seat's current occupant via 0xCB440, submits an eject action via
// 0xE8E50, notifies the vehicle via 0xCECF0 on acceptance, and returns 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_boarding_eject_occupant {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t get_seat_occupant_target = 0xcb440u;
inline constexpr std::uint32_t submit_action_target = 0xe8e50u;
inline constexpr std::uint32_t notify_vehicle_target = 0xcecf0u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint16_t invalid_seat = 0xffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t stack_frame_bytes = 0x20u;
inline constexpr std::uint8_t unit_type_bitmask = 0x3u;
inline constexpr std::uint32_t seat_def_stride = 0xb0u;
inline constexpr std::uint32_t eject_action_type = 0x20u;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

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
    std::uint32_t tag_datum;
    std::uint8_t reserved_04[0x10];
    std::uint32_t parent_handle;
    std::uint8_t reserved_18[0x92];
    std::uint8_t object_type;
    std::uint8_t reserved_ab[0x151];
    std::int16_t parent_seat_index;
};
static_assert(offsetof(ObjectRecord, tag_datum) == 0x0u);
static_assert(offsetof(ObjectRecord, parent_handle) == 0x14u);
static_assert(offsetof(ObjectRecord, object_type) == 0xaau);
static_assert(offsetof(ObjectRecord, parent_seat_index) == 0x1fcu);

struct UnitTagHeader {
    std::uint8_t reserved_00[0x1cc];
    std::uint32_t seats_ptr;
};
static_assert(offsetof(UnitTagHeader, seats_ptr) == 0x1ccu);

struct SeatDefinition {
    std::uint8_t reserved_00[0x3e];
    std::int16_t boarding_seat_index;
};
static_assert(offsetof(SeatDefinition, boarding_seat_index) == 0x3eu);

namespace unit_boarding_eject_occupant {

enum class Access : unsigned {
    obj_table_ptr_read,
    obj_table_data_read,
    arg_unit_handle_read,
    unit_header_ptr_read,
    unit_parent_read,
    vehicle_header_ptr_read,
    vehicle_type_read,
    unit_seat_read,
    vehicle_tag_datum_read,
    tag_table_ptr_read,
    vehicle_tag_data_read,
    vehicle_seats_ptr_read,
    boarding_seat_index_read,
    arg_flag_a_read,
    arg_flag_b_read,
    action_type_write,
    action_flag_a_write,
    action_flag_b_write,
};

enum class Outcome : unsigned {
    no_parent_vehicle,
    parent_not_unit,
    invalid_seat,
    no_boarding_seat,
    boarding_seat_empty,
    occupant_is_self,
    action_rejected,
    ejected_occupant,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
    const std::uint32_t obj_headers = memory.load32(
        obj_table_data_read, obj_table + offsetof(ObjectHeaderTable, entries_ptr));
    frame.alloc_and_push_ebp();
    const std::uint32_t unit_handle = memory.load32(arg_unit_handle_read, frame.esp_off(0x28u));
    const std::uint32_t unit_idx_x3 = frame.compute_unit_index_x3(unit_handle);
    const std::uint32_t unit_ptr = memory.load32(
        unit_header_ptr_read, obj_headers + unit_idx_x3 * 4u + offsetof(ObjectHeaderEntry, object_ptr));

    frame.push_esi();
    const std::uint32_t parent_handle = memory.load32(
        unit_parent_read, unit_ptr + offsetof(ObjectRecord, parent_handle));
    if (frame.is_invalid_handle(parent_handle)) {
        frame.finish(false);
        return Outcome::no_parent_vehicle;
    }

    const std::uint32_t parent_idx_x3 = frame.compute_parent_index_x3(parent_handle);
    frame.push_edi();
    const std::uint32_t vehicle_ptr = memory.load32(
        vehicle_header_ptr_read, obj_headers + parent_idx_x3 * 4u + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint8_t vehicle_type = memory.load8(
        vehicle_type_read, vehicle_ptr + offsetof(ObjectRecord, object_type));
    if (!frame.is_unit_type(vehicle_type)) {
        frame.finish(true);
        return Outcome::parent_not_unit;
    }

    const std::uint16_t seat_raw = memory.load16(
        unit_seat_read, unit_ptr + offsetof(ObjectRecord, parent_seat_index));
    if (frame.is_invalid_seat(seat_raw)) {
        frame.finish(true);
        return Outcome::invalid_seat;
    }

    const std::uint32_t tag_datum = memory.load32(
        vehicle_tag_datum_read, vehicle_ptr + offsetof(ObjectRecord, tag_datum));
    const std::uint32_t tag_table = memory.load32(tag_table_ptr_read, tag_instances_global);
    const std::uint32_t tag_off = frame.compute_tag_offset(tag_datum);
    const std::uint32_t tag_data = memory.load32(
        vehicle_tag_data_read, tag_table + tag_off + 8u);
    const std::uint32_t seat_idx_sext = frame.sext_seat_index(seat_raw);
    const std::uint32_t seats_ptr = memory.load32(
        vehicle_seats_ptr_read, tag_data + offsetof(UnitTagHeader, seats_ptr));
    const std::uint32_t seat_def = frame.compute_seat_def_ptr(seat_idx_sext, seats_ptr);
    const std::uint16_t boarding_raw = memory.load16(
        boarding_seat_index_read, seat_def + offsetof(SeatDefinition, boarding_seat_index));
    if (frame.is_invalid_seat(boarding_raw)) {
        frame.finish(true);
        return Outcome::no_boarding_seat;
    }

    const std::uint32_t occupant = frame.call_get_seat_occupant(parent_handle, get_seat_occupant_target);
    if (frame.is_invalid_handle(occupant)) {
        frame.finish(true);
        return Outcome::boarding_seat_empty;
    }
    if (frame.equals_self(occupant, unit_handle)) {
        frame.finish(true);
        return Outcome::occupant_is_self;
    }

    const std::uint8_t flag_a = memory.load8(arg_flag_a_read, frame.esp_off(0x34u));
    const std::uint8_t flag_b = memory.load8(arg_flag_b_read, frame.esp_off(0x38u));
    frame.set_action_ptr_edi();
    memory.store32(action_type_write, frame.esp_off(0xcu), eject_action_type);
    memory.store8(action_flag_a_write, frame.esp_off(0x10u), flag_a);
    memory.store8(action_flag_b_write, frame.esp_off(0x11u), flag_b);
    const std::uint8_t accepted = frame.call_submit_action(submit_action_target);
    if (!frame.is_nonzero_byte(accepted)) {
        frame.finish(true);
        return Outcome::action_rejected;
    }

    frame.call_notify_vehicle(notify_vehicle_target);
    frame.finish(true);
    return Outcome::ejected_occupant;
}

} // namespace unit_boarding_eject_occupant
} // namespace halo2::native_unit_boarding_eject_occupant
