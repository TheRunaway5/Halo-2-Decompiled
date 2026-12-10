#pragma once
// Native TU1.5 dialogue admission weight evaluator (217470).
// Checks whether a speaker unit (EBX) recently spoke within the vocalization
// cooldown window (using global dialogue state [0x505E74], active record list
// [0x505E70], and team hostility 0x217310); returns reduced weight [0x46A0CC]
// if the latest qualifying record belongs to the same speaker, otherwise
// default weight [0x46A0D0] in XMM0 (RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_dialogue_admission_weight {

inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t globals_tag_global = 0x4ecc1cu;
inline constexpr std::uint32_t default_weight_global = 0x46a0d0u;
inline constexpr std::uint32_t matched_weight_global = 0x46a0ccu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t object_header_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t dialogue_state_global = 0x505e74u;
inline constexpr std::uint32_t game_time_global = 0x51df54u;
inline constexpr std::uint32_t dialogue_records_array_global = 0x505e70u;

inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t header_ptr_offset = 0x8u;
inline constexpr std::uint32_t team_state_stride = 0x7dcu;
inline constexpr std::uint32_t vocalization_delay_offset = 0x24u;
inline constexpr std::uint32_t dialogue_record_stride = 0x54u;
inline constexpr std::uint32_t team_hostile_target = 0x217310u;

struct GlobalsDialogueLayout {
    std::byte pad_00[0xc8];
    std::uint32_t ai_globals_count; // +0xc8
    std::uint32_t ai_globals_ptr;   // +0xcc
};
static_assert(offsetof(GlobalsDialogueLayout, ai_globals_count) == 0xc8u);
static_assert(offsetof(GlobalsDialogueLayout, ai_globals_ptr) == 0xccu);

struct AiGlobalsDialogueLayout {
    std::byte pad_00[0x64];
    std::uint32_t dialogue_tag_datum; // +0x64
};
static_assert(offsetof(AiGlobalsDialogueLayout, dialogue_tag_datum) == 0x64u);

struct UnitTeamLayout {
    std::byte pad_00[0x138];
    std::uint16_t team_id; // +0x138
};
static_assert(offsetof(UnitTeamLayout, team_id) == 0x138u);

struct GameTimeDialogueLayout {
    std::byte pad_00[0x2];
    std::int16_t tick_rate; // +0x02
    std::byte pad_04[0x4];
    std::uint32_t cur_tick; // +0x08
};
static_assert(offsetof(GameTimeDialogueLayout, tick_rate) == 0x2u);
static_assert(offsetof(GameTimeDialogueLayout, cur_tick) == 0x8u);

struct DialogueTeamStateLayout {
    std::byte pad_00[0x7d0];
    std::uint32_t active_list_head; // +0x7d0
};
static_assert(offsetof(DialogueTeamStateLayout, active_list_head) == 0x7d0u);

struct DialogueRecordLayout {
    std::byte pad_00[0x4];
    std::uint32_t speaker_datum; // +0x04
    std::byte pad_08[0xc];
    std::uint32_t expire_tick;   // +0x14
    std::byte pad_18[0x38];
    std::uint32_t next_datum;    // +0x50
};
static_assert(offsetof(DialogueRecordLayout, speaker_datum) == 0x4u);
static_assert(offsetof(DialogueRecordLayout, expire_tick) == 0x14u);
static_assert(offsetof(DialogueRecordLayout, next_datum) == 0x50u);
static_assert(sizeof(DialogueRecordLayout) == dialogue_record_stride);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct dialogue_admission_weight {
    enum class Access : unsigned {
        globals_tag_ptr,
        default_weight_load,
        default_weight_spill,
        ai_globals_count_read,
        ai_globals_ptr_read,
        dialogue_tag_datum_read,
        tag_instances_ptr,
        dialogue_def_ptr,
        object_array_ptr,
        object_headers_ptr,
        unit_object_ptr,
        unit_team_read,
        dialogue_state_ptr,
        game_time_ptr,
        game_tick_read,
        tick_rate_read,
        vocalizations_ptr,
        vocalization_idx_arg,
        active_list_head_read,
        vocalization_delay_read,
        delay_float_spill,
        delay_float_reload,
        delay_int_spill,
        delay_int_reload,
        records_array_ptr,
        records_data_ptr,
        record_tick_read,
        record_next_read,
        matched_weight_load,
        record_speaker_read,
        default_weight_reload,
    };

    enum class Outcome : unsigned {
        null_globals,
        empty_ai_globals,
        invalid_dialogue_tag,
        null_dialogue_def,
        empty_active_list,
        no_qualifying_record,
        speaker_mismatch,
        speaker_matched,
    };

    template<class Memory, class Frame>
    static Outcome evaluate(Memory &memory, Frame &frame, std::uint32_t speaker_datum) {
        using enum Access;

        frame.open_frame();
        const std::uint32_t globals = memory.load32(globals_tag_ptr, globals_tag_global);
        const bool globals_ok = frame.test_non_null(globals);
        const std::uint32_t def_w = memory.load32(default_weight_load, default_weight_global);
        memory.store32(default_weight_spill, frame.esp_offset(0u), def_w);
        if (!globals_ok) {
            frame.close_early();
            return Outcome::null_globals;
        }

        const std::uint32_t ai_cnt = memory.load32(
            ai_globals_count_read, at(globals, offsetof(GlobalsDialogueLayout, ai_globals_count)));
        if (!frame.test_positive(ai_cnt)) {
            frame.close_early();
            return Outcome::empty_ai_globals;
        }

        const std::uint32_t ai_ptr = memory.load32(
            ai_globals_ptr_read, at(globals, offsetof(GlobalsDialogueLayout, ai_globals_ptr)));
        const std::uint32_t dlg_tag = memory.load32(
            dialogue_tag_datum_read, at(ai_ptr, offsetof(AiGlobalsDialogueLayout, dialogue_tag_datum)));
        if (frame.is_invalid_datum(dlg_tag)) {
            frame.close_early();
            return Outcome::invalid_dialogue_tag;
        }

        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t tag_off = frame.tag_offset_and_save_edi(dlg_tag);
        const std::uint32_t dlg_def = memory.load32(dialogue_def_ptr, tags + tag_off + tag_instance_def_offset);
        if (!frame.test_non_null(dlg_def)) {
            frame.close_after_edi();
            return Outcome::null_dialogue_def;
        }

        const std::uint32_t slot_words = frame.slot_triple_index(speaker_datum);
        const std::uint32_t obj_arr = memory.load32(object_array_ptr, object_header_array_global);
        const std::uint32_t obj_hdrs = memory.load32(object_headers_ptr, at(obj_arr, array_data_offset));
        const std::uint32_t unit_ptr = memory.load32(unit_object_ptr, obj_hdrs + slot_words * 4u + header_ptr_offset);
        frame.zero_eax();
        (void)memory.load16(unit_team_read, at(unit_ptr, offsetof(UnitTeamLayout, team_id)));
        frame.push_esi();
        const std::uint32_t side = frame.call_team_hostile();

        const std::uint32_t dlg_state = memory.load32(dialogue_state_ptr, dialogue_state_global);
        const std::uint32_t time_ptr = memory.load32(game_time_ptr, game_time_global);
        const std::uint32_t cur_tick = memory.load32(game_tick_read, at(time_ptr, offsetof(GameTimeDialogueLayout, cur_tick)));
        const std::uint32_t tick_rate = widen16(memory.load16(
            tick_rate_read, at(time_ptr, offsetof(GameTimeDialogueLayout, tick_rate))));
        const std::uint32_t voc_table = memory.load32(vocalizations_ptr, at(dlg_def, 4u));
        const std::uint32_t team_state = frame.compute_team_state(side, dlg_state);
        const std::uint32_t voc_idx = widen16(memory.load16(vocalization_idx_arg, frame.esp_offset(0x14u)));
        std::uint32_t cur_datum = memory.load32(
            active_list_head_read, at(team_state, offsetof(DialogueTeamStateLayout, active_list_head)));
        const std::uint32_t voc_off = frame.compute_voc_offset(voc_idx);
        frame.cvtsi32_tick_rate(tick_rate);
        const std::uint32_t delay_f = memory.load32(vocalization_delay_read, voc_table + voc_off + vocalization_delay_offset);
        const std::uint32_t scaled_bits = frame.mul_delay_float(delay_f);
        memory.store32(delay_float_spill, frame.esp_offset(0x14u), scaled_bits);
        const std::uint32_t reloaded_f = memory.load32(delay_float_reload, frame.esp_offset(0x14u));
        const std::uint32_t delay_i = frame.x87_round_to_int(reloaded_f);
        memory.store32(delay_int_spill, frame.esp_offset(0xcu), delay_i);
        const std::uint32_t reloaded_i = memory.load32(delay_int_reload, frame.esp_offset(0xcu));
        const std::uint32_t cutoff_tick = frame.add_cutoff_and_init_match(cur_tick, reloaded_i);

        if (frame.is_invalid_datum(cur_datum)) {
            (void)memory.load32(default_weight_reload, frame.esp_offset(0x8u));
            frame.close_full();
            return Outcome::empty_active_list;
        }

        const std::uint32_t rec_arr = memory.load32(records_array_ptr, dialogue_records_array_global);
        const std::uint32_t rec_data = memory.load32(records_data_ptr, at(rec_arr, array_data_offset));
        frame.push_ebp();

        std::uint32_t last_match = invalid_datum;
        for (;;) {
            const std::uint32_t rec_off = frame.record_offset(cur_datum);
            const std::uint32_t rec_tick = memory.load32(
                record_tick_read, at(rec_data + rec_off, offsetof(DialogueRecordLayout, expire_tick)));
            const std::uint32_t rec_ptr = frame.add_record_base(rec_off, rec_data);
            if (frame.is_gt_cutoff(rec_tick, cutoff_tick)) {
                frame.mark_loop_cutoff_stop();
                break;
            }
            last_match = frame.record_match(cur_datum);
            cur_datum = memory.load32(record_next_read, at(rec_ptr, offsetof(DialogueRecordLayout, next_datum)));
            if (frame.is_invalid_datum(cur_datum)) {
                frame.mark_loop_list_end();
                break;
            }
        }

        const bool no_match = frame.cmp_match_invalid_and_pop_ebp(last_match);
        if (no_match) {
            (void)memory.load32(default_weight_reload, frame.esp_offset(0x8u));
            frame.close_full();
            return Outcome::no_qualifying_record;
        }

        (void)memory.load32(matched_weight_load, matched_weight_global);
        const std::uint32_t match_off = frame.matched_record_offset(last_match);
        const std::uint32_t rec_speaker = memory.load32(
            record_speaker_read, at(rec_data + match_off, offsetof(DialogueRecordLayout, speaker_datum)));
        if (frame.cmp_speaker_equal(rec_speaker, speaker_datum)) {
            frame.close_full();
            return Outcome::speaker_matched;
        }

        (void)memory.load32(default_weight_reload, frame.esp_offset(0x8u));
        frame.close_full();
        return Outcome::speaker_mismatch;
    }
};

} // namespace halo2::native_dialogue_admission_weight
