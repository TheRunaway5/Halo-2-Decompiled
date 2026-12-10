#pragma once
// Native TU1.5 unit speech lipsync dispatcher (18F810).
// Pure logic: resolves the sound permutation's extra-info lipsync chunk via the
// sound gestalt (0x52D664), gates on positive chunk size, lipsync globals enabled
// flag, and object type check (0xBCDF0), builds a stack lipsync descriptor, and
// invokes unit_speech_lipsync_apply (110B60).
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_lipsync_dispatch {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t lipsync_globals_global = 0x4f9b5cu;
inline constexpr std::uint32_t object_type_check_target = 0xbcdf0u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t extra_info_stride = 0x2cu;
inline constexpr std::uint32_t chunk_entry_shift = 4u;
inline constexpr std::uint32_t unit_type_mask = 0x3u;
inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t ret_pop_bytes = 16u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct SoundDefinition {
    std::uint8_t reserved[0xe];
    std::int16_t extra_info_index;
};
static_assert(offsetof(SoundDefinition, extra_info_index) == 0xeu);

struct SoundGestalt {
    std::uint8_t reserved[0x54];
    std::uint32_t extra_infos_ptr;
};
static_assert(offsetof(SoundGestalt, extra_infos_ptr) == 0x54u);

struct ExtraInfoEntry {
    std::uint32_t reserved0;
    std::uint32_t block_ptr;
    std::uint8_t reserved1[0x24];
};
static_assert(sizeof(ExtraInfoEntry) == extra_info_stride);
static_assert(offsetof(ExtraInfoEntry, block_ptr) == 0x4u);

struct ExtraInfoBlock {
    std::uint32_t reserved0;
    std::uint32_t data_base_ptr;
    std::uint32_t reserved1;
    std::uint32_t chunks_ptr;
};
static_assert(offsetof(ExtraInfoBlock, data_base_ptr) == 0x4u);
static_assert(offsetof(ExtraInfoBlock, chunks_ptr) == 0xcu);

struct PermutationEntry {
    std::uint8_t reserved[0x5];
    std::int8_t chunk_index;
};
static_assert(offsetof(PermutationEntry, chunk_index) == 0x5u);

struct LipsyncChunkEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t data_offset;
    std::uint32_t data_size;
};
static_assert(sizeof(LipsyncChunkEntry) == 0x10u);
static_assert(offsetof(LipsyncChunkEntry, data_offset) == 0x8u);
static_assert(offsetof(LipsyncChunkEntry, data_size) == 0xcu);

struct LipsyncGlobals {
    std::uint8_t reserved[0x29];
    std::uint8_t enabled;
};
static_assert(offsetof(LipsyncGlobals, enabled) == 0x29u);

namespace unit_speech_lipsync_dispatch {

enum class Access : unsigned {
    tag_instances_read,
    arg_sound_datum_read,
    sound_def_read,
    extra_info_idx_read,
    sound_gestalt_read,
    extra_infos_ptr_read,
    extra_info_block_read,
    arg_perm_entry_read,
    perm_chunk_idx_read,
    chunks_ptr_read,
    chunk_size_read,
    lipsync_globals_read,
    lipsync_enabled_read,
    arg_unit_handle_check_read,
    arg_playback_time_read,
    data_base_ptr_read,
    chunk_offset_read,
    arg_unit_handle_call_read,
    local_desc_ptr_write,
    local_desc_size_write,
};

enum class Outcome : unsigned {
    empty_chunk,
    lipsync_disabled,
    not_unit_type,
    dispatched_lipsync,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.open_frame_and_save_ebx_ebp();
    const std::uint32_t sound_datum = memory.load32(arg_sound_datum_read, frame.esp_off(0x18u));
    const std::uint32_t tag_off = frame.compute_tag_offset(sound_datum, datum_index_mask, tag_entry_shift);
    const std::uint32_t sound_def = memory.load32(sound_def_read, tags + tag_off + offsetof(TagInstance, definition_ptr));
    const std::uint16_t extra_idx16 = memory.load16(extra_info_idx_read, sound_def + offsetof(SoundDefinition, extra_info_index));
    const std::uint32_t gestalt = memory.load32(sound_gestalt_read, sound_gestalt_global);
    const std::uint32_t extra_off = frame.scale_extra_info_index(extra_idx16, extra_info_stride);
    const std::uint32_t extra_infos = memory.load32(extra_infos_ptr_read, gestalt + offsetof(SoundGestalt, extra_infos_ptr));
    frame.push_esi_edi();
    const std::uint32_t block = memory.load32(extra_info_block_read, extra_infos + extra_off + offsetof(ExtraInfoEntry, block_ptr));
    const std::uint32_t perm_ptr = memory.load32(arg_perm_entry_read, frame.esp_off(0x24u));
    const std::uint8_t chunk_idx8 = memory.load8(perm_chunk_idx_read, perm_ptr + offsetof(PermutationEntry, chunk_index));
    const std::uint32_t chunks = memory.load32(chunks_ptr_read, block + offsetof(ExtraInfoBlock, chunks_ptr));
    const std::uint32_t chunk_off = frame.shift_chunk_index(chunk_idx8, chunk_entry_shift);
    const std::uint32_t chunk_size = memory.load32(chunk_size_read, chunks + chunk_off + offsetof(LipsyncChunkEntry, data_size));
    const std::uint32_t chunk_ptr = frame.finish_chunk_ptr_and_test_size(chunks, chunk_off, chunk_size);
    if (!frame.is_positive_dword()) {
        frame.finish();
        return Outcome::empty_chunk;
    }

    const std::uint32_t lg = memory.load32(lipsync_globals_read, lipsync_globals_global);
    const std::uint8_t enabled = memory.load8(lipsync_enabled_read, lg + offsetof(LipsyncGlobals, enabled));
    if (!frame.is_byte_nonzero(enabled)) {
        frame.finish();
        return Outcome::lipsync_disabled;
    }

    const std::uint32_t unit_h = memory.load32(arg_unit_handle_check_read, frame.esp_off(0x1cu));
    if (!frame.check_object_is_unit(unit_h, unit_type_mask, object_type_check_target)) {
        frame.finish();
        return Outcome::not_unit_type;
    }

    const std::uint32_t playback_time = memory.load32(arg_playback_time_read, frame.esp_off(0x28u));
    const std::uint32_t data_base = memory.load32(data_base_ptr_read, block + offsetof(ExtraInfoBlock, data_base_ptr));
    const std::uint32_t chunk_data_off = memory.load32(chunk_offset_read, chunk_ptr + offsetof(LipsyncChunkEntry, data_offset));
    frame.push_playback_and_desc_ptr(playback_time);
    const std::uint32_t unit_h2 = memory.load32(arg_unit_handle_call_read, frame.esp_off(0x24u));
    const std::uint32_t resolved_data = frame.sum_data_ptr_and_push_datum(data_base, chunk_data_off, sound_datum);
    memory.store32(local_desc_ptr_write, frame.esp_off(0x20u), resolved_data);
    memory.store32(local_desc_size_write, frame.esp_off(0x1cu), chunk_size);
    frame.call_apply_lipsync(unit_h2);
    frame.finish();
    return Outcome::dispatched_lipsync;
}

} // namespace unit_speech_lipsync_dispatch
} // namespace halo2::native_unit_speech_lipsync_dispatch
