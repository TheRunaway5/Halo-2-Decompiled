#pragma once
// Native TU1.5 unit speech mouth & lipsync updater (18F510).
// Pure logic: verifies the sound tag enables speech/lipsync (flags, sound class
// bit 1 via 0x228220, valid extra-info entry, and resource residency via 0x130980),
// converts playback time to mouth sample index, samples mouth amplitude (21F860),
// steps unit mouth aperture (18F7A0), and dispatches lipsync (18F810).
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_update_mouth_and_lipsync {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t sample_rate_scale_global = 0x46a20cu;
inline constexpr std::uint32_t sound_class_lookup_target = 0x228220u;
inline constexpr std::uint32_t resource_ready_check_target = 0x130980u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint8_t sound_skip_flag_mask = 0x2u;
inline constexpr std::uint8_t class_speech_bit_shift = 1u;
inline constexpr std::uint16_t invalid_extra_info = 0xffffu;
inline constexpr std::uint32_t extra_info_stride = 0x2cu;
inline constexpr std::uint32_t resource_check_mode = 0x2u;
inline constexpr std::uint32_t perm_entry_shift = 4u;
inline constexpr std::uint32_t ret_pop_bytes = 16u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct SoundDefinition {
    std::uint8_t reserved0;
    std::uint8_t flags_byte;
    std::int8_t sound_class;
    std::uint8_t reserved1[0x5];
    std::int16_t first_pitch_range;
    std::uint8_t reserved2[0x4];
    std::uint16_t extra_info_index;
};
static_assert(offsetof(SoundDefinition, flags_byte) == 0x1u);
static_assert(offsetof(SoundDefinition, sound_class) == 0x2u);
static_assert(offsetof(SoundDefinition, first_pitch_range) == 0x8u);
static_assert(offsetof(SoundDefinition, extra_info_index) == 0xeu);

struct SoundClassEntry {
    std::uint8_t reserved[0x8];
    std::uint8_t flags;
};
static_assert(offsetof(SoundClassEntry, flags) == 0x8u);

struct SoundGestalt {
    std::uint8_t reserved0[0x24];
    std::uint32_t pitch_ranges_ptr;
    std::uint32_t reserved1;
    std::uint32_t permutations_ptr;
    std::uint8_t reserved2[0x24];
    std::uint32_t extra_infos_ptr;
};
static_assert(offsetof(SoundGestalt, pitch_ranges_ptr) == 0x24u);
static_assert(offsetof(SoundGestalt, permutations_ptr) == 0x2cu);
static_assert(offsetof(SoundGestalt, extra_infos_ptr) == 0x54u);

struct ExtraInfoEntry {
    std::uint32_t cached_count;
    std::uint32_t block_ptr;
    std::uint8_t resource_key[0x24];
};
static_assert(sizeof(ExtraInfoEntry) == extra_info_stride);
static_assert(offsetof(ExtraInfoEntry, cached_count) == 0x0u);
static_assert(offsetof(ExtraInfoEntry, resource_key) == 0x8u);

struct PitchRangeEntry {
    std::uint8_t reserved[0x8];
    std::int16_t first_permutation;
    std::uint16_t perm_count;
};
static_assert(sizeof(PitchRangeEntry) == 0xcu);
static_assert(offsetof(PitchRangeEntry, first_permutation) == 0x8u);

namespace unit_speech_update_mouth_and_lipsync {

enum class Access : unsigned {
    tag_instances_read,
    arg_perm_idx_read,
    sound_def_read,
    sound_flags_read,
    sound_class_read,
    class_flags_read,
    extra_info_idx_read,
    sound_gestalt_check_read,
    extra_infos_ptr_read,
    extra_cached_count_read,
    first_pitch_range_read,
    arg_pitch_range_idx_read,
    sound_gestalt_update_read,
    pitch_ranges_ptr_read,
    arg_playback_time_float_read,
    sample_rate_scale_read,
    local_scaled_float_write,
    local_scaled_float_x87_read,
    local_sample_int_write,
    local_sample_int_read,
    arg_unit_handle_aperture_read,
    pr_first_perm_read,
    arg_playback_time_dispatch_read,
    perms_ptr_read,
    arg_unit_handle_dispatch_read,
};

enum class Outcome : unsigned {
    flag_bit1_set,
    class_flag_clear,
    invalid_extra_info,
    null_extra_entry,
    resource_unavailable,
    updated_speech,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_masked = frame.mask_sound_datum_and_push_ebp(datum_index_mask);
    const std::uint32_t perm_idx = memory.load32(arg_perm_idx_read, frame.esp_off(0x10u));
    const std::uint32_t tag_off = frame.shift_tag_and_push_esi(tag_masked, tag_entry_shift);
    const std::uint32_t sound_def = memory.load32(sound_def_read, tags + tag_off + offsetof(TagInstance, definition_ptr));
    const std::uint8_t sflags = memory.load8(sound_flags_read, sound_def + offsetof(SoundDefinition, flags_byte));
    if (frame.has_skip_flag(sflags, sound_skip_flag_mask)) {
        frame.finish(false);
        return Outcome::flag_bit1_set;
    }
    const std::uint8_t sclass = memory.load8(sound_class_read, sound_def + offsetof(SoundDefinition, sound_class));
    const std::uint32_t cls_ptr = frame.call_sound_class_lookup(sclass, sound_class_lookup_target);
    const std::uint8_t cflags = memory.load8(class_flags_read, cls_ptr + offsetof(SoundClassEntry, flags));
    if (!frame.class_enables_speech(cflags, class_speech_bit_shift)) {
        frame.finish(false);
        return Outcome::class_flag_clear;
    }
    const std::uint16_t extra_idx = memory.load16(extra_info_idx_read, sound_def + offsetof(SoundDefinition, extra_info_index));
    if (frame.is_invalid_extra_info(extra_idx, invalid_extra_info)) {
        frame.finish(false);
        return Outcome::invalid_extra_info;
    }

    const std::uint32_t gestalt = memory.load32(sound_gestalt_check_read, sound_gestalt_global);
    frame.push_ebx_and_sext_extra(extra_idx);
    const std::uint32_t extras = memory.load32(extra_infos_ptr_read, gestalt + offsetof(SoundGestalt, extra_infos_ptr));
    const std::uint32_t entry_ptr = frame.compute_extra_entry_ptr(extras, extra_info_stride);
    if (frame.is_zero_entry()) {
        frame.finish(true);
        return Outcome::null_extra_entry;
    }
    if (!frame.call_resource_ready_check(entry_ptr + std::uint32_t(offsetof(ExtraInfoEntry, resource_key)),
                                         resource_check_mode, resource_ready_check_target)) {
        const std::uint32_t cached = memory.load32(extra_cached_count_read, entry_ptr + offsetof(ExtraInfoEntry, cached_count));
        if (!frame.is_positive_cached_count(cached)) {
            frame.finish(true);
            return Outcome::resource_unavailable;
        }
    }

    const std::uint16_t first_pr = memory.load16(first_pitch_range_read, sound_def + offsetof(SoundDefinition, first_pitch_range));
    const std::uint32_t pr_idx = memory.load32(arg_pitch_range_idx_read, frame.esp_off(0x14u));
    const std::uint32_t gestalt2 = memory.load32(sound_gestalt_update_read, sound_gestalt_global);
    const std::uint32_t pr_base = memory.load32(pitch_ranges_ptr_read, gestalt2 + offsetof(SoundGestalt, pitch_ranges_ptr));
    const std::uint32_t time_bits = memory.load32(arg_playback_time_float_read, frame.esp_off(0x1cu));
    const std::uint32_t scale_bits = memory.load32(sample_rate_scale_read, sample_rate_scale_global);
    const std::uint32_t pr_ptr = frame.scale_time_and_resolve_pr(first_pr, pr_idx, pr_base, time_bits, scale_bits);
    memory.store32(local_scaled_float_write, frame.esp_off(0x18u), frame.xmm0_bits());
    const std::uint32_t scaled_bits = memory.load32(local_scaled_float_x87_read, frame.esp_off(0x18u));
    const std::uint32_t sample_int = frame.x87_round_to_int(scaled_bits);
    memory.store32(local_sample_int_write, frame.esp_off(0x14u), sample_int);
    const std::uint32_t sample_arg = memory.load32(local_sample_int_read, frame.esp_off(0x14u));
    frame.call_read_mouth_sample(sample_arg, perm_idx);
    const std::uint32_t unit_h = memory.load32(arg_unit_handle_aperture_read, frame.esp_off(0x10u));
    frame.call_step_mouth_aperture(unit_h);

    const std::uint16_t first_perm = memory.load16(pr_first_perm_read, pr_ptr + offsetof(PitchRangeEntry, first_permutation));
    const std::uint32_t ptime_raw = memory.load32(arg_playback_time_dispatch_read, frame.esp_off(0x1cu));
    const std::uint32_t perms = memory.load32(perms_ptr_read, gestalt2 + offsetof(SoundGestalt, permutations_ptr));
    const std::uint32_t unit_h2 = memory.load32(arg_unit_handle_dispatch_read, frame.esp_off(0x10u));
    frame.call_dispatch_lipsync(first_perm, perm_idx, perms, ptime_raw, unit_h2, perm_entry_shift);
    frame.finish(true);
    return Outcome::updated_speech;
}

} // namespace unit_speech_update_mouth_and_lipsync
} // namespace halo2::native_unit_speech_update_mouth_and_lipsync
