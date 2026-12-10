#pragma once
// Native TU1.5 sound permutation mouth-amplitude sample reader (21F860).
// Pure logic: resolves the sound pitch range and permutation via the sound
// gestalt (0x52D664), verifies the permutation index is in [0, perm_count),
// resolves its extra-info mouth sample array, clamps sample_index into
// [0, sample_count-1], and scales the unsigned sample byte by *(0x46A0C4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_perm_mouth_sample_read {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t byte_scale_global = 0x46a0c4u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t extra_info_stride = 0x2cu;
inline constexpr std::uint32_t perm_entry_shift = 4u;
inline constexpr std::uint32_t chunk_entry_shift = 4u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct SoundDefinition {
    std::uint8_t reserved0[0x8];
    std::int16_t first_pitch_range;
    std::uint8_t reserved1[0x4];
    std::int16_t extra_info_index;
};
static_assert(offsetof(SoundDefinition, first_pitch_range) == 0x8u);
static_assert(offsetof(SoundDefinition, extra_info_index) == 0xeu);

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

struct PitchRangeEntry {
    std::uint8_t reserved[0x8];
    std::int16_t first_permutation;
    std::int16_t permutation_count;
};
static_assert(sizeof(PitchRangeEntry) == 0xcu);
static_assert(offsetof(PitchRangeEntry, first_permutation) == 0x8u);
static_assert(offsetof(PitchRangeEntry, permutation_count) == 0xau);

struct ExtraInfoBlock {
    std::uint32_t reserved0;
    std::uint32_t data_base_ptr;
    std::uint32_t reserved1;
    std::uint32_t chunks_ptr;
};
static_assert(offsetof(ExtraInfoBlock, data_base_ptr) == 0x4u);
static_assert(offsetof(ExtraInfoBlock, chunks_ptr) == 0xcu);

struct MouthChunkEntry {
    std::uint32_t sample_offset;
    std::uint32_t sample_count;
};
static_assert(offsetof(MouthChunkEntry, sample_offset) == 0x0u);
static_assert(offsetof(MouthChunkEntry, sample_count) == 0x4u);

namespace sound_perm_mouth_sample_read {

enum class Access : unsigned {
    arg_sample_index_read,
    tag_instances_read,
    sound_def_read,
    first_pitch_range_read,
    sound_gestalt_read,
    pitch_ranges_ptr_read,
    perm_count_read,
    extra_info_idx_read,
    first_perm_read,
    extra_infos_ptr_read,
    perms_ptr_read,
    extra_info_block_read,
    chunks_ptr_read,
    perm_chunk_idx_read,
    sample_count_read,
    data_base_ptr_read,
    sample_offset_read,
    sample_byte_read,
    byte_scale_read,
};

enum class Outcome : unsigned {
    perm_out_of_range,
    empty_mouth_samples,
    negative_sample_clamped_zero,
    sample_clamped_max,
    sample_in_range,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebp();
    const std::uint32_t sample_arg = memory.load32(arg_sample_index_read, frame.esp_off(8u));
    const std::uint32_t tag_off = frame.prepare_tag_offset_save_esi(datum_index_mask, tag_entry_shift);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t sound_def = memory.load32(sound_def_read, tags + tag_off + offsetof(TagInstance, definition_ptr));
    const std::uint16_t first_pr = memory.load16(first_pitch_range_read, sound_def + offsetof(SoundDefinition, first_pitch_range));
    const std::uint32_t pr_scaled3 = frame.add_pitch_range_and_test_perm(first_pr);
    const std::uint32_t gestalt = memory.load32(sound_gestalt_read, sound_gestalt_global);
    frame.push_edi();
    const std::uint32_t pr_base = memory.load32(pitch_ranges_ptr_read, gestalt + offsetof(SoundGestalt, pitch_ranges_ptr));
    const std::uint32_t pr_ptr = frame.resolve_pr_ptr(pr_base, pr_scaled3);

    if (frame.is_perm_negative()) {
        frame.clamp_perm_zero();
    } else {
        const std::uint16_t perm_cnt = memory.load16(perm_count_read, pr_ptr + offsetof(PitchRangeEntry, permutation_count));
        frame.clamp_perm_upper(perm_cnt);
    }

    if (!frame.clamped_perm_matches()) {
        frame.finish_zero();
        return Outcome::perm_out_of_range;
    }

    const std::uint16_t extra_idx = memory.load16(extra_info_idx_read, sound_def + offsetof(SoundDefinition, extra_info_index));
    const std::uint16_t first_perm = memory.load16(first_perm_read, pr_ptr + offsetof(PitchRangeEntry, first_permutation));
    const std::uint32_t extra_off = frame.scale_extra_info(extra_idx, extra_info_stride);
    const std::uint32_t extra_infos = memory.load32(extra_infos_ptr_read, gestalt + offsetof(SoundGestalt, extra_infos_ptr));
    const std::uint32_t perms = memory.load32(perms_ptr_read, gestalt + offsetof(SoundGestalt, permutations_ptr));
    const std::uint32_t block = memory.load32(extra_info_block_read, extra_infos + extra_off + 0x4u);
    const std::uint32_t perm_idx_abs = frame.add_perm_index(first_perm);
    const std::uint32_t chunks = memory.load32(chunks_ptr_read, block + offsetof(ExtraInfoBlock, chunks_ptr));
    const std::uint32_t perm_off = frame.shift_perm_index(perm_idx_abs, perm_entry_shift);
    const std::uint8_t chunk_idx8 = memory.load8(perm_chunk_idx_read, perms + perm_off + 0x5u);
    const std::uint32_t chunk_off = frame.shift_chunk_index(chunk_idx8, chunk_entry_shift);
    const std::uint32_t sample_cnt = memory.load32(sample_count_read, chunks + chunk_off + offsetof(MouthChunkEntry, sample_count));
    const std::uint32_t chunk_ptr = frame.finish_chunk_ptr_and_test_count(chunks, chunk_off, sample_cnt);
    if (!frame.is_positive_dword()) {
        frame.finish_zero();
        return Outcome::empty_mouth_samples;
    }

    Outcome out = Outcome::sample_in_range;
    std::uint32_t clamped_sample = 0u;
    if (frame.is_sample_arg_negative(sample_arg)) {
        clamped_sample = frame.clamp_sample_zero();
        out = Outcome::negative_sample_clamped_zero;
    } else {
        const bool was_clamped = frame.clamp_sample_upper(sample_arg, sample_cnt, clamped_sample);
        if (was_clamped) out = Outcome::sample_clamped_max;
    }

    const std::uint32_t data_base = memory.load32(data_base_ptr_read, block + offsetof(ExtraInfoBlock, data_base_ptr));
    const std::uint32_t sample_off = memory.load32(sample_offset_read, chunk_ptr + offsetof(MouthChunkEntry, sample_offset));
    const std::uint32_t sample_addr = frame.compute_sample_addr(data_base, sample_off, clamped_sample);
    const std::uint8_t raw_byte = memory.load8(sample_byte_read, sample_addr);
    frame.pop_edi_esi_and_convert(raw_byte);
    const std::uint32_t scale_bits = memory.load32(byte_scale_read, byte_scale_global);
    frame.scale_and_finish(scale_bits);
    return out;
}

} // namespace sound_perm_mouth_sample_read
} // namespace halo2::native_sound_perm_mouth_sample_read
