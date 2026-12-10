#pragma once
// Native TU1.5 object function override setter (10FC30).
// Pure logic: sets or updates a timed object function override entry,
// allocating either an existing slot, a free slot, or evicting the oldest
// start_tick slot, and sets bit 1 on the object's override flag byte (+0xC1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_function_override_set {

inline constexpr std::uint32_t frame_period_global = 0x46a17cu;
inline constexpr std::uint32_t object_function_globals_global = 0x51daf4u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t override_slot_count = 0x20u;
inline constexpr std::uint32_t entry_stride = 0x14u;
inline constexpr std::uint32_t handle_table_offset = 0x280u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t oldest_tick_init = 0x7fffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint8_t object_override_flag_bit = 0x2u;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct OverrideEntry {
    std::uint32_t function_name;
    std::uint32_t start_value_bits;
    std::uint32_t target_value_bits;
    std::uint32_t start_tick;
    std::uint32_t duration_ticks;
};
static_assert(sizeof(OverrideEntry) == entry_stride);
static_assert(offsetof(OverrideEntry, start_tick) == 0xcu);
static_assert(offsetof(OverrideEntry, duration_ticks) == 0x10u);

struct ObjectTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data;
};
static_assert(offsetof(ObjectTable, data) == 0x44u);

struct ObjectHeader {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeader, object_ptr) == 0x8u);

struct ObjectFlags {
    std::uint8_t reserved[0xc1];
    std::uint8_t override_flags;
};
static_assert(offsetof(ObjectFlags, override_flags) == 0xc1u);

struct GameTimeGlobals {
    std::uint16_t reserved0;
    std::uint16_t ticks_per_second;
    std::uint32_t reserved1;
    std::uint32_t current_tick;
};
static_assert(offsetof(GameTimeGlobals, ticks_per_second) == 0x2u);
static_assert(offsetof(GameTimeGlobals, current_tick) == 0x8u);

namespace object_function_override_set {

enum class Access : unsigned {
    frame_period_read,
    arg_object_handle_read,
    arg_func_name_read,
    local_slot_init_write,
    arg_target_val_read,
    local_cur_val_read,
    local_slot_read,
    globals_ptr_read,
    alloc_handle_read,
    alloc_start_tick_read,
    reload_object_handle_read,
    reload_func_name_read,
    obj_table_ptr_read,
    obj_table_data_read,
    obj_header_ptr_read,
    slot_handle_write,
    game_time_ptr_read,
    entry_func_name_write,
    entry_start_val_write,
    entry_target_val_write,
    current_tick_read,
    entry_start_tick_write,
    ticks_per_second_read,
    local_float_spill_write,
    local_float_spill_read,
    local_int_spill_write,
    local_int_spill_read,
    entry_duration_write,
    obj_flags_read,
    obj_flags_write,
};

enum class Outcome : unsigned {
    invalid_object_handle,
    zero_function_name,
    invalid_function_name,
    updated_existing_slot,
    allocated_free_slot,
    evicted_oldest_slot,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t period_bits = memory.load32(frame_period_read, frame_period_global);
    frame.scale_duration(period_bits);
    frame.sub_esp_push_ebx();
    const std::uint32_t obj_handle = memory.load32(arg_object_handle_read, frame.esp_off(0x10u));
    if (frame.push_ebp_check_invalid_handle(obj_handle)) {
        frame.finish(false);
        return Outcome::invalid_object_handle;
    }

    frame.push_esi();
    const std::uint32_t func_name = memory.load32(arg_func_name_read, frame.esp_off(0x1cu));
    if (frame.is_zero_name(func_name)) {
        frame.finish(true);
        return Outcome::zero_function_name;
    }
    if (frame.is_invalid_name(func_name)) {
        frame.finish(true);
        return Outcome::invalid_function_name;
    }

    frame.push_query_args(func_name);
    memory.store32(local_slot_init_write, frame.esp_off(0x18u), invalid_handle);
    frame.call_override_query();

    const bool had_override = frame.check_query_found();
    const std::uint32_t target_bits = memory.load32(arg_target_val_read, frame.esp_off(0x20u));
    frame.set_target_val(target_bits);
    const std::uint32_t cur_bits = memory.load32(local_cur_val_read, frame.esp_off(0x10u));
    frame.set_start_val(cur_bits, had_override);

    std::uint32_t slot = memory.load32(local_slot_read, frame.esp_off(0xcu));
    const bool need_alloc = frame.is_invalid_slot(slot);
    frame.push_edi();
    const std::uint32_t globals = memory.load32(globals_ptr_read, object_function_globals_global);

    Outcome outcome = Outcome::updated_existing_slot;
    std::uint32_t commit_handle = obj_handle;
    std::uint32_t commit_name = func_name;
    if (need_alloc) {
        frame.init_slot_scan(globals);
        std::uint32_t scan_idx = 0u;
        std::uint32_t handle_ptr = globals + handle_table_offset;
        std::uint32_t tick_ptr = globals + offsetof(OverrideEntry, start_tick);
        bool found_free = false;
        while (true) {
            const std::uint32_t h = memory.load32(alloc_handle_read, handle_ptr);
            if (frame.is_free_slot_handle(h)) {
                found_free = true;
                break;
            }
            const std::uint32_t st = memory.load32(alloc_start_tick_read, tick_ptr);
            frame.update_oldest_slot(st, scan_idx);
            if (!frame.advance_slot_scan(scan_idx, handle_ptr, tick_ptr)) break;
        }
        slot = frame.resolve_allocated_slot(found_free, scan_idx);
        outcome = found_free ? Outcome::allocated_free_slot : Outcome::evicted_oldest_slot;
        commit_handle = memory.load32(reload_object_handle_read, frame.esp_off(0x1cu));
        commit_name = memory.load32(reload_func_name_read, frame.esp_off(0x20u));
    }

    const std::uint32_t hdr_idx3 = frame.compute_object_header_index3(commit_handle);
    const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
    const std::uint32_t obj_data = memory.load32(obj_table_data_read, obj_table + offsetof(ObjectTable, data));
    const std::uint32_t obj_ptr = memory.load32(obj_header_ptr_read, obj_data + hdr_idx3 * 4u + offsetof(ObjectHeader, object_ptr));

    memory.store32(slot_handle_write, globals + handle_table_offset + slot * 4u, commit_handle);
    const std::uint32_t entry_ptr = frame.compute_entry_ptr(globals, slot);
    const std::uint32_t time_globals = memory.load32(game_time_ptr_read, game_time_globals_global);

    memory.store32(entry_func_name_write, entry_ptr + offsetof(OverrideEntry, function_name), commit_name);
    memory.store32(entry_start_val_write, entry_ptr + offsetof(OverrideEntry, start_value_bits), frame.start_val_bits());
    const bool keep_duration = frame.zero_and_compare_duration();
    memory.store32(entry_target_val_write, entry_ptr + offsetof(OverrideEntry, target_value_bits), frame.target_val_bits());
    const std::uint32_t cur_tick = memory.load32(current_tick_read, time_globals + offsetof(GameTimeGlobals, current_tick));
    memory.store32(entry_start_tick_write, entry_ptr + offsetof(OverrideEntry, start_tick), cur_tick);
    frame.pop_edi_and_select_duration(keep_duration);

    const std::uint16_t tps_raw = memory.load16(ticks_per_second_read, time_globals + offsetof(GameTimeGlobals, ticks_per_second));
    const std::uint32_t dur_float_bits = frame.compute_duration_ticks_float(tps_raw);
    memory.store32(local_float_spill_write, frame.esp_off(0x18u), dur_float_bits);
    const std::uint32_t spilled_float = memory.load32(local_float_spill_read, frame.esp_off(0x18u));
    const std::uint32_t rounded_ticks = frame.x87_round_to_int(spilled_float);
    memory.store32(local_int_spill_write, frame.esp_off(0x1cu), rounded_ticks);
    const std::uint32_t dur_ticks = memory.load32(local_int_spill_read, frame.esp_off(0x1cu));
    memory.store32(entry_duration_write, entry_ptr + offsetof(OverrideEntry, duration_ticks), dur_ticks);

    const std::uint8_t flags_byte = memory.load8(obj_flags_read, obj_ptr + offsetof(ObjectFlags, override_flags));
    const std::uint8_t next_flags = frame.set_override_flag_bit(flags_byte);
    memory.store8(obj_flags_write, obj_ptr + offsetof(ObjectFlags, override_flags), next_flags);

    frame.finish(true);
    return outcome;
}

} // namespace object_function_override_set
} // namespace halo2::native_object_function_override_set
