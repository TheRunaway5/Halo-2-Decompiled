#pragma once
// Pure game logic for object animation remaining ticks query, 10F510.
// Resolves an object handle, checks scenery type and active animation manager,
// queries the animation definition, computes remaining animation ticks minus
// a 2-tick lead margin, and clamps negative results to zero.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_animation_remaining_ticks {

inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint16_t invalid_index16 = 0xffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t frame_period_global = 0x46a17cu;
inline constexpr std::uint32_t ticks_per_second_global = 0x46a20cu;
inline constexpr std::uint32_t anim_definition_query_target = 0xb8780u;
inline constexpr std::uint8_t scenery_object_type = 6u;
inline constexpr std::uint32_t stack_frame_bytes = 8u;
inline constexpr std::uint32_t lead_tick_adjustment = 0xfffffffeu; // -2

struct ObjectHeaderTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(ObjectHeaderTable, entries_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint16_t salt;
    std::uint8_t flags;
    std::uint8_t object_type;
    std::uint16_t size;
    std::uint16_t reserved_06;
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 12u);
static_assert(offsetof(ObjectHeaderEntry, object_type) == 0x3u);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct ObjectRecord {
    std::uint8_t reserved_00[0x12a];
    std::int16_t animation_manager_offset;
};
static_assert(offsetof(ObjectRecord, animation_manager_offset) == 0x12au);

struct AnimationManager {
    std::uint32_t state_datum;
    std::uint16_t reserved_04;
    std::uint16_t state_index;
    std::uint8_t reserved_08[0x14];
    std::uint32_t current_frame_bits;
    std::uint8_t reserved_20[0x48];
    std::uint32_t graph_tag;
};
static_assert(offsetof(AnimationManager, state_datum) == 0x0u);
static_assert(offsetof(AnimationManager, state_index) == 0x6u);
static_assert(offsetof(AnimationManager, current_frame_bits) == 0x1cu);
static_assert(offsetof(AnimationManager, graph_tag) == 0x68u);

struct AnimationDefinition {
    std::uint8_t reserved_00[0x14];
    std::int16_t frame_count;
};
static_assert(offsetof(AnimationDefinition, frame_count) == 0x14u);

namespace object_animation_remaining_ticks {

enum class Access : unsigned {
    table_ptr_read,
    table_data_read,
    header_type_read,
    header_object_read,
    anim_offset_check_read,
    anim_offset_load_read,
    anim_graph_check_read,
    anim_state_check_read,
    anim_index_check_read,
    post_state_check_read,
    frame_period_read,
    post_index_check_read,
    current_frame_read,
    def_frame_count_read,
    ticks_per_second_read,
    local_float_spill_write,
    local_float_spill_read,
    local_int_spill_write,
    local_int_spill_read,
};

enum class Outcome : unsigned {
    invalid_handle_return,
    wrong_object_type,
    no_animation_manager,
    no_anim_graph,
    no_anim_state,
    no_anim_index,
    computed_no_post_state,
    computed_no_post_index,
    computed_with_elapsed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue();
    const std::uint32_t handle = frame.object_handle();
    if (frame.is_invalid_handle(handle)) {
        frame.finish(false);
        return Outcome::invalid_handle_return;
    }

    const std::uint32_t table_ptr = memory.load32(table_ptr_read, object_header_table_global);
    const std::uint32_t entry_offset = frame.entry_offset(handle);
    frame.push_esi();
    const std::uint32_t entries_base = memory.load32(
        table_data_read, table_ptr + offsetof(ObjectHeaderTable, entries_ptr));
    const std::uint32_t byte_offset = frame.scale_entry_offset(entry_offset);
    const std::uint8_t object_type = memory.load8(
        header_type_read, entries_base + byte_offset + offsetof(ObjectHeaderEntry, object_type));
    if (!frame.is_scenery_type(object_type)) {
        frame.finish(true);
        return Outcome::wrong_object_type;
    }

    const std::uint32_t object_ptr = memory.load32(
        header_object_read, entries_base + byte_offset + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint16_t anim_off_check = memory.load16(
        anim_offset_check_read, object_ptr + offsetof(ObjectRecord, animation_manager_offset));
    if (frame.is_invalid16(anim_off_check)) {
        frame.finish(true);
        return Outcome::no_animation_manager;
    }

    const std::uint16_t anim_off_raw = memory.load16(
        anim_offset_load_read, object_ptr + offsetof(ObjectRecord, animation_manager_offset));
    const std::uint32_t anim_mgr = frame.resolve_anim_manager(object_ptr, anim_off_raw);

    const std::uint32_t graph_tag = memory.load32(
        anim_graph_check_read, anim_mgr + offsetof(AnimationManager, graph_tag));
    if (frame.is_invalid32(graph_tag)) {
        frame.finish(true);
        return Outcome::no_anim_graph;
    }

    const std::uint32_t state_datum = memory.load32(
        anim_state_check_read, anim_mgr + offsetof(AnimationManager, state_datum));
    if (frame.is_invalid32(state_datum)) {
        frame.finish(true);
        return Outcome::no_anim_state;
    }

    const std::uint16_t state_index = memory.load16(
        anim_index_check_read, anim_mgr + offsetof(AnimationManager, state_index));
    if (frame.is_invalid16(state_index)) {
        frame.finish(true);
        return Outcome::no_anim_index;
    }

    frame.call_anim_definition_query(anim_mgr, anim_definition_query_target);

    const std::uint32_t post_mgr = frame.post_anim_manager();
    const std::uint32_t post_state = memory.load32(
        post_state_check_read, post_mgr + offsetof(AnimationManager, state_datum));
    const bool post_state_invalid = frame.check_post_state_invalid(post_state);
    frame.zero_elapsed_time();
    const std::uint32_t period_bits = memory.load32(frame_period_read, frame_period_global);
    frame.set_frame_period(period_bits);

    Outcome outcome = Outcome::computed_no_post_state;
    if (!post_state_invalid) {
        const std::uint16_t post_index = memory.load16(
            post_index_check_read, post_mgr + offsetof(AnimationManager, state_index));
        if (frame.check_post_index_invalid(post_index)) {
            outcome = Outcome::computed_no_post_index;
        } else {
            const std::uint32_t cur_frame_bits = memory.load32(
                current_frame_read, post_mgr + offsetof(AnimationManager, current_frame_bits));
            frame.compute_elapsed_time(cur_frame_bits);
            outcome = Outcome::computed_with_elapsed;
        }
    }

    const std::uint32_t anim_def = frame.anim_definition();
    const std::uint16_t frame_count_raw = memory.load16(
        def_frame_count_read, anim_def + offsetof(AnimationDefinition, frame_count));
    frame.begin_remaining_time(frame_count_raw);
    const std::uint32_t tps_bits = memory.load32(ticks_per_second_read, ticks_per_second_global);
    const std::uint32_t remaining_ticks_float_bits = frame.finish_remaining_ticks_float(tps_bits);

    memory.store32(local_float_spill_write, frame.esp_off(8u), remaining_ticks_float_bits);
    const std::uint32_t spilled_float_bits = memory.load32(local_float_spill_read, frame.esp_off(8u));
    const std::uint32_t spilled_int_bits = frame.x87_round_to_int(spilled_float_bits);
    memory.store32(local_int_spill_write, frame.esp_off(0xcu), spilled_int_bits);
    const std::uint16_t rounded_ticks_raw = memory.load16(local_int_spill_read, frame.esp_off(0xcu));
    frame.apply_lead_and_clamp(rounded_ticks_raw);
    frame.finish(true);
    return outcome;
}

} // namespace object_animation_remaining_ticks
} // namespace halo2::native_object_animation_remaining_ticks
