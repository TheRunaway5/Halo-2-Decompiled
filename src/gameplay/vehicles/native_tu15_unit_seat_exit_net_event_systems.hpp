#pragma once
// Pure game logic for unit seat exit network event emitter, B2DC0.
// In simulation mode 5, resolves the unit's parent vehicle and seat index,
// builds a 12-byte event payload on stack, and emits it via 0xB8050.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_seat_exit_net_event {

inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t event_context_global = 0x4db69cu;
inline constexpr std::uint32_t emit_event_target = 0xb8050u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint16_t invalid_seat = 0xffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;

struct GameOptions {
    std::uint8_t reserved_00[0xc];
    std::int8_t simulation_mode;
};
static_assert(offsetof(GameOptions, simulation_mode) == 0xcu);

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

struct UnitRecord {
    std::uint8_t reserved_00[0x14];
    std::uint32_t parent_handle;
    std::uint8_t reserved_18[0x1e4];
    std::int16_t parent_seat_index;
};
static_assert(offsetof(UnitRecord, parent_handle) == 0x14u);
static_assert(offsetof(UnitRecord, parent_seat_index) == 0x1fcu);

namespace unit_seat_exit_net_event {

enum class Access : unsigned {
    game_options_ptr_read,
    sim_mode_read,
    obj_table_ptr_read,
    obj_table_data_read,
    obj_header_ptr_read,
    unit_parent_read,
    unit_seat_read,
    payload_unit_write,
    event_context_read,
    payload_parent_write,
    payload_seat_write,
};

enum class Outcome : unsigned {
    mode_lt_4,
    mode_gt_5,
    mode_four_skipped,
    no_parent_vehicle,
    invalid_seat_index,
    sent_event,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t opts = memory.load32(game_options_ptr_read, game_options_ptr_global);
    const std::uint8_t mode_raw = memory.load8(sim_mode_read, opts + offsetof(GameOptions, simulation_mode));
    const std::uint32_t mode = frame.sext_mode_and_alloc(mode_raw);

    if (frame.is_mode_lt_4(mode)) {
        frame.finish();
        return Outcome::mode_lt_4;
    }
    if (frame.is_mode_gt_5(mode)) {
        frame.finish();
        return Outcome::mode_gt_5;
    }
    if (frame.reduce_mode_is_four(mode)) {
        frame.finish();
        return Outcome::mode_four_skipped;
    }

    const std::uint32_t unit_handle = frame.unit_handle();
    const std::uint32_t scaled_idx = frame.compute_unit_index_x3(unit_handle);
    const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
    const std::uint32_t obj_headers = memory.load32(
        obj_table_data_read, obj_table + offsetof(ObjectHeaderTable, entries_ptr));
    const std::uint32_t unit_ptr = memory.load32(
        obj_header_ptr_read, obj_headers + scaled_idx * 4u + offsetof(ObjectHeaderEntry, object_ptr));

    const std::uint32_t parent_handle = memory.load32(
        unit_parent_read, unit_ptr + offsetof(UnitRecord, parent_handle));
    if (frame.is_invalid_handle(parent_handle)) {
        frame.finish();
        return Outcome::no_parent_vehicle;
    }

    const std::uint16_t seat_raw = memory.load16(
        unit_seat_read, unit_ptr + offsetof(UnitRecord, parent_seat_index));
    if (frame.is_invalid_seat(seat_raw)) {
        frame.finish();
        return Outcome::invalid_seat_index;
    }

    memory.store32(payload_unit_write, frame.esp_off(4u), unit_handle);
    const std::uint32_t event_ctx = memory.load32(event_context_read, event_context_global);
    frame.push_event_context(event_ctx);
    memory.store32(payload_parent_write, frame.esp_off(0xcu), parent_handle);
    const std::uint32_t seat_sext = frame.prepare_seat_and_push_mid(seat_raw);
    memory.store32(payload_seat_write, frame.esp_off(0xcu), seat_sext);
    frame.push_tail_and_emit(emit_event_target);
    frame.finish();
    return Outcome::sent_event;
}

} // namespace unit_seat_exit_net_event
} // namespace halo2::native_unit_seat_exit_net_event
