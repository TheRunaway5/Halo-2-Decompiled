#pragma once
// Native TU1.5 unit speech lipsync applier (110B60).
// Pure logic: resolves the unit object and tag definition, selects positive
// per-unit speech rate over the default constant (0x46A2BC), records the active
// sound handle, checks cinematic override state when the anim track is valid,
// and forwards the lipsync packet to 110520.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_lipsync_apply {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t default_rate_global = 0x46a2bcu;
inline constexpr std::uint32_t zero_float_global = 0x46a0e8u;
inline constexpr std::uint32_t cinematic_globals_global = 0x4eabc4u;
inline constexpr std::uint32_t cinematic_override_check_target = 0x11e010u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint16_t invalid_track_slot = 0xffffu;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct UnitObject {
    std::uint32_t tag_datum;
    std::uint8_t reserved[0x33a];
    std::int16_t anim_block_offset;
};
static_assert(offsetof(UnitObject, tag_datum) == 0x0u);
static_assert(offsetof(UnitObject, anim_block_offset) == 0x33eu);

struct UnitDefinition {
    std::uint8_t reserved[0x1e4];
    std::uint32_t speech_rate_bits;
};
static_assert(offsetof(UnitDefinition, speech_rate_bits) == 0x1e4u);

struct UnitAnimBlock {
    std::uint8_t reserved[0x30];
    std::uint8_t lipsync_header[0x6];
    std::uint16_t track_slot;
    std::uint32_t sound_handle;
};
static_assert(offsetof(UnitAnimBlock, lipsync_header) == 0x30u);
static_assert(offsetof(UnitAnimBlock, track_slot) == 0x36u);
static_assert(offsetof(UnitAnimBlock, sound_handle) == 0x38u);

struct CinematicGlobals {
    std::uint8_t reserved[0x81];
    std::uint8_t active_flag;
};
static_assert(offsetof(CinematicGlobals, active_flag) == 0x81u);

namespace unit_speech_lipsync_apply {

enum class Access : unsigned {
    object_table_read,
    object_data_read,
    default_rate_read,
    object_ptr_read,
    tag_instances_read,
    anim_offset_read,
    unit_tag_datum_read,
    unit_def_ptr_read,
    local_rate_default_write,
    unit_def_rate_read,
    zero_float_read,
    local_rate_override_write,
    track_slot_read,
    arg_sound_handle_read,
    sound_handle_write,
    cinematic_globals_read,
    cinematic_active_read,
    local_override_clear_write,
    local_override_set_write,
    local_override_reload_read,
    local_rate_reload_read,
    arg_playback_time_read,
    arg_lipsync_data_read,
};

enum class Outcome : unsigned {
    invalid_track_slot,
    applied_cinematic_inactive,
    applied_override_false,
    applied_override_true,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ecx_slot();
    const std::uint32_t table = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t data = memory.load32(object_data_read, table + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t def_rate = memory.load32(default_rate_read, default_rate_global);
    const std::uint32_t entry_off = frame.load_default_rate_and_entry_offset(def_rate, handle_index_mask);
    const std::uint32_t unit = memory.load32(object_ptr_read, data + entry_off + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.push_esi();
    const std::uint16_t anim_off16 = memory.load16(anim_offset_read, unit + offsetof(UnitObject, anim_block_offset));
    const std::uint32_t anim_ptr = frame.resolve_anim_ptr(unit, anim_off16);
    const std::uint32_t tag_datum = memory.load32(unit_tag_datum_read, unit + offsetof(UnitObject, tag_datum));
    const std::uint32_t tag_off = frame.compute_tag_offset(tag_datum, handle_index_mask, tag_entry_shift);
    const std::uint32_t unit_def = memory.load32(unit_def_ptr_read, tags + tag_off + offsetof(TagInstance, definition_ptr));
    memory.store32(local_rate_default_write, frame.esp_off(4u), frame.xmm0_bits());
    const std::uint32_t def_rate_bits = memory.load32(unit_def_rate_read, unit_def + offsetof(UnitDefinition, speech_rate_bits));
    const std::uint32_t zero_bits = memory.load32(zero_float_read, zero_float_global);
    if (frame.load_and_is_positive_rate(def_rate_bits, zero_bits)) {
        memory.store32(local_rate_override_write, frame.esp_off(4u), frame.xmm0_bits());
    }
    const std::uint16_t track = memory.load16(track_slot_read, anim_ptr + offsetof(UnitAnimBlock, track_slot));
    const bool track_invalid = frame.is_invalid_track(track, invalid_track_slot);
    const std::uint32_t snd = memory.load32(arg_sound_handle_read, frame.esp_off(0xcu));
    memory.store32(sound_handle_write, anim_ptr + offsetof(UnitAnimBlock, sound_handle), snd);
    if (track_invalid) {
        frame.finish();
        return Outcome::invalid_track_slot;
    }

    const std::uint32_t cin_g = memory.load32(cinematic_globals_read, cinematic_globals_global);
    const std::uint8_t cin_active = memory.load8(cinematic_active_read, cin_g + offsetof(CinematicGlobals, active_flag));
    const bool active_nz = frame.is_byte_nonzero(cin_active);
    memory.store8(local_override_clear_write, frame.esp_off(0xcu), 0u);
    Outcome out = Outcome::applied_cinematic_inactive;
    if (active_nz) {
        if (frame.call_cinematic_check(cinematic_override_check_target)) {
            memory.store8(local_override_set_write, frame.esp_off(0xcu), 1u);
            out = Outcome::applied_override_true;
        } else {
            out = Outcome::applied_override_false;
        }
    }

    const std::uint32_t flag_word = memory.load32(local_override_reload_read, frame.esp_off(0xcu));
    const std::uint32_t rate_word = memory.load32(local_rate_reload_read, frame.esp_off(4u));
    const std::uint32_t time_word = memory.load32(arg_playback_time_read, frame.esp_off(0x14u));
    frame.push_flag_arg(flag_word);
    const std::uint32_t data_ptr = memory.load32(arg_lipsync_data_read, frame.esp_off(0x14u));
    frame.call_lipsync_eval(data_ptr, rate_word, time_word, anim_ptr + std::uint32_t(offsetof(UnitAnimBlock, lipsync_header)));
    frame.finish();
    return out;
}

} // namespace unit_speech_lipsync_apply
} // namespace halo2::native_unit_speech_lipsync_apply
