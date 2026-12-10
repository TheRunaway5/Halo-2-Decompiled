#pragma once
// Native TU1.5 object function override query (10FB70).
// Pure logic: searches the 32-slot object function override table for
// (object_handle, function_name), interpolates start->target over duration
// ticks (or clamps to target when elapsed >= duration or duration == 0), and
// outputs the value and slot index.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_function_override_query {

inline constexpr std::uint32_t object_function_globals_global = 0x51daf4u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t override_slot_count = 0x20u;
inline constexpr std::uint32_t entry_stride = 0x14u;
inline constexpr std::uint32_t handle_table_offset = 0x280u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct OverrideEntry {
    std::uint32_t function_name;
    std::uint32_t start_value_bits;
    std::uint32_t target_value_bits;
    std::uint32_t start_tick;
    std::uint32_t duration_ticks;
};
static_assert(sizeof(OverrideEntry) == entry_stride);
static_assert(offsetof(OverrideEntry, function_name) == 0x0u);
static_assert(offsetof(OverrideEntry, start_value_bits) == 0x4u);
static_assert(offsetof(OverrideEntry, target_value_bits) == 0x8u);
static_assert(offsetof(OverrideEntry, start_tick) == 0xcu);
static_assert(offsetof(OverrideEntry, duration_ticks) == 0x10u);

struct GameTimeGlobals {
    std::uint8_t reserved[0x8];
    std::uint32_t current_tick;
};
static_assert(offsetof(GameTimeGlobals, current_tick) == 0x8u);

namespace object_function_override_query {

enum class Access : unsigned {
    out_slot_ptr_init_read,
    func_name_arg_read,
    out_slot_init_write,
    globals_ptr_read,
    slot_handle_read,
    slot_func_name_read,
    entry_duration_read,
    entry_start_val_read,
    entry_target_val_read,
    game_time_ptr_read,
    current_tick_read,
    entry_start_tick_read,
    out_value_ptr_interp_read,
    out_value_interp_write,
    out_slot_ptr_interp_read,
    out_slot_interp_write,
    out_value_ptr_clamp_read,
    out_slot_ptr_clamp_read,
    out_value_clamp_write,
    out_slot_clamp_write,
};

enum class Outcome : unsigned {
    invalid_object_handle,
    not_found,
    found_interpolated,
    found_elapsed_complete,
    found_zero_duration,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t out_slot_ptr = memory.load32(out_slot_ptr_init_read, frame.esp_off(0xcu));
    const bool invalid = frame.begin_check_object_handle();
    frame.push_ebp();
    const std::uint32_t func_name = memory.load32(func_name_arg_read, frame.esp_off(0x8u));
    memory.store32(out_slot_init_write, out_slot_ptr, invalid_handle);
    if (invalid) {
        frame.finish_invalid();
        return Outcome::invalid_object_handle;
    }

    frame.push_esi_edi();
    const std::uint32_t globals = memory.load32(globals_ptr_read, object_function_globals_global);
    frame.init_search(globals);

    std::uint32_t slot = 0u;
    std::uint32_t handle_ptr = globals + handle_table_offset;
    std::uint32_t entry_ptr = globals;
    bool found = false;
    while (true) {
        const std::uint32_t slot_handle = memory.load32(slot_handle_read, handle_ptr);
        if (frame.handle_matches(slot_handle)) {
            const std::uint32_t slot_name = memory.load32(slot_func_name_read, entry_ptr);
            if (frame.name_matches(slot_name, func_name)) {
                found = true;
                break;
            }
        }
        if (!frame.advance_search(slot, handle_ptr, entry_ptr)) break;
    }

    if (!found) {
        frame.finish_not_found();
        return Outcome::not_found;
    }

    const std::uint32_t match_entry = frame.compute_match_entry(globals, slot);
    const std::uint32_t duration = memory.load32(entry_duration_read, match_entry + offsetof(OverrideEntry, duration_ticks));
    const std::uint32_t start_bits = memory.load32(entry_start_val_read, match_entry + offsetof(OverrideEntry, start_value_bits));
    frame.set_start_val(start_bits);
    const std::uint32_t target_bits = memory.load32(entry_target_val_read, match_entry + offsetof(OverrideEntry, target_value_bits));
    frame.set_target_val(target_bits);
    frame.set_match_entry_reg(match_entry);

    const std::uint32_t time_globals = memory.load32(game_time_ptr_read, game_time_globals_global);
    const std::uint32_t cur_tick = memory.load32(current_tick_read, time_globals + offsetof(GameTimeGlobals, current_tick));
    const std::uint32_t start_tick = memory.load32(entry_start_tick_read, match_entry + offsetof(OverrideEntry, start_tick));
    const std::uint32_t elapsed = frame.compute_elapsed(cur_tick, start_tick);

    const bool elapsed_lt_duration = frame.is_elapsed_lt_duration(elapsed, duration);
    if (elapsed_lt_duration) {
        if (!frame.is_zero_duration(duration)) {
            const std::uint32_t out_val_ptr = memory.load32(out_value_ptr_interp_read, frame.esp_off(0x14u));
            const std::uint32_t interp_bits = frame.interpolate(elapsed, duration);
            memory.store32(out_value_interp_write, out_val_ptr, interp_bits);
            const std::uint32_t out_slot_p = memory.load32(out_slot_ptr_interp_read, frame.esp_off(0x18u));
            frame.pop_edi_esi_for_interp();
            memory.store32(out_slot_interp_write, out_slot_p, slot);
            frame.finish_found_interp();
            return Outcome::found_interpolated;
        }
    }

    const std::uint32_t out_val_ptr = memory.load32(out_value_ptr_clamp_read, frame.esp_off(0x14u));
    const std::uint32_t out_slot_p = memory.load32(out_slot_ptr_clamp_read, frame.esp_off(0x18u));
    memory.store32(out_value_clamp_write, out_val_ptr, frame.target_val_bits());
    frame.pop_edi_for_clamp();
    memory.store32(out_slot_clamp_write, out_slot_p, slot);
    frame.finish_found_clamp();
    return elapsed_lt_duration ? Outcome::found_zero_duration : Outcome::found_elapsed_complete;
}

} // namespace object_function_override_query
} // namespace halo2::native_object_function_override_query
