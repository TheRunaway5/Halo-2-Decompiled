#pragma once
// Native TU1.5 controller seated vehicle look-invert predicate (21EF20).
// Pure logic: resolves controller -> player -> unit -> parent vehicle/turret
// seat and returns AL = 1 iff parent unit type is 3 or 5 and seat flags bit 2
// is set.
#include <cstddef>
#include <cstdint>

namespace halo2::native_controller_seat_allows_look_invert {

inline constexpr std::uint32_t player_mapping_global = 0x4f54f0u;
inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint16_t invalid_seat_index = 0xffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint16_t vehicle_type_primary = 3u;
inline constexpr std::uint16_t vehicle_type_secondary = 5u;
inline constexpr std::uint32_t seat_stride = 0xb0u;
inline constexpr std::uint32_t seat_flag_shift = 2u;
inline constexpr std::uint8_t seat_flag_bit_mask = 1u;

struct PlayerMapping {
    std::uint8_t reserved[0x1c];
    std::uint32_t controller_player_handles[4];
};
static_assert(offsetof(PlayerMapping, controller_player_handles) == 0x1cu);

struct DatumTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct PlayerRecord {
    std::uint8_t reserved[0x2c];
    std::uint32_t unit_handle;
};
static_assert(offsetof(PlayerRecord, unit_handle) == 0x2cu);

struct ObjectHeaderEntry {
    std::uint32_t reserved[2];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct UnitObject {
    std::uint32_t tag_datum;
    std::uint8_t reserved0[0x10];
    std::uint32_t parent_handle;
    std::uint8_t reserved1[0x1e4];
    std::int16_t seat_index;
};
static_assert(offsetof(UnitObject, tag_datum) == 0x0u);
static_assert(offsetof(UnitObject, parent_handle) == 0x14u);
static_assert(offsetof(UnitObject, seat_index) == 0x1fcu);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct UnitDefinition {
    std::uint8_t reserved0[0x1cc];
    std::uint32_t seats_ptr;
    std::uint8_t reserved1[0x20];
    std::uint16_t unit_category;
};
static_assert(offsetof(UnitDefinition, seats_ptr) == 0x1ccu);
static_assert(offsetof(UnitDefinition, unit_category) == 0x1f0u);

namespace controller_seat_allows_look_invert {

enum class Access : unsigned {
    player_mapping_read,
    controller_player_read,
    players_table_read,
    players_data_read,
    player_unit_read,
    object_table_read,
    object_data_read,
    unit_ptr_read,
    unit_parent_read,
    unit_seat_read,
    parent_ptr_read,
    parent_tag_read,
    tag_instances_read,
    parent_def_read,
    parent_category_read,
    seats_ptr_read,
    seat_flags_read,
};

enum class Outcome : unsigned {
    no_unit,
    no_parent_or_seat,
    category_mismatch,
    seat_flag_clear,
    seat_flag_set,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    if (frame.is_controller_invalid(invalid_handle)) {
        frame.set_ecx_invalid();
    } else {
        const std::uint32_t map = memory.load32(player_mapping_read, player_mapping_global);
        const std::uint32_t ph = memory.load32(controller_player_read, map + offsetof(PlayerMapping, controller_player_handles) + frame.eax_val() * 4u);
        if (frame.is_player_invalid(ph, invalid_handle)) {
            frame.set_ecx_invalid();
        } else {
            const std::uint32_t ptbl = memory.load32(players_table_read, players_table_global);
            const std::uint32_t pdata = memory.load32(players_data_read, ptbl + offsetof(DatumTable, data_ptr));
            const std::uint32_t poff = frame.compute_player_off(ph, handle_index_mask, player_stride);
            const std::uint32_t uh = memory.load32(player_unit_read, pdata + poff + offsetof(PlayerRecord, unit_handle));
            frame.set_ecx_unit(uh);
        }
    }

    if (frame.clear_al_and_is_unit_invalid(invalid_handle)) {
        frame.finish_no_esi();
        return Outcome::no_unit;
    }

    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t odata = memory.load32(object_data_read, otbl + offsetof(DatumTable, data_ptr));
    const std::uint32_t uidx = frame.prep_unit_lookup_and_push_esi(handle_index_mask);
    const std::uint32_t uobj = memory.load32(unit_ptr_read, odata + uidx * sizeof(ObjectHeaderEntry) + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t parent_h = memory.load32(unit_parent_read, uobj + offsetof(UnitObject, parent_handle));
    if (frame.is_parent_invalid(parent_h, invalid_handle)) {
        frame.finish_with_esi();
        return Outcome::no_parent_or_seat;
    }
    const std::uint16_t seat16 = memory.load16(unit_seat_read, uobj + offsetof(UnitObject, seat_index));
    if (frame.is_seat_invalid(seat16, invalid_seat_index)) {
        frame.finish_with_esi();
        return Outcome::no_parent_or_seat;
    }

    const std::uint32_t pidx = frame.prep_parent_lookup(parent_h, handle_index_mask);
    const std::uint32_t pobj = memory.load32(parent_ptr_read, odata + pidx * sizeof(ObjectHeaderEntry) + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t ptag = memory.load32(parent_tag_read, pobj + offsetof(UnitObject, tag_datum));
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t toff = frame.compute_tag_off(ptag, handle_index_mask, tag_entry_shift);
    const std::uint32_t pdef = memory.load32(parent_def_read, tags + toff + offsetof(TagInstance, definition_ptr));
    const std::uint16_t cat = memory.load16(parent_category_read, pdef + offsetof(UnitDefinition, unit_category));
    if (!frame.is_supported_category(cat, vehicle_type_primary, vehicle_type_secondary)) {
        frame.finish_with_esi();
        return Outcome::category_mismatch;
    }

    const std::uint32_t seats = memory.load32(seats_ptr_read, pdef + offsetof(UnitDefinition, seats_ptr));
    const std::uint32_t soff = frame.compute_seat_off(seat_stride);
    const std::uint32_t sflags = memory.load32(seat_flags_read, seats + soff);
    const bool allowed = frame.test_seat_flag(sflags, seat_flag_shift, seat_flag_bit_mask);
    frame.finish_with_esi();
    return allowed ? Outcome::seat_flag_set : Outcome::seat_flag_clear;
}

} // namespace controller_seat_allows_look_invert
} // namespace halo2::native_controller_seat_allows_look_invert
