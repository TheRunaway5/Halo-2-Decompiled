#pragma once
// Native TU1.5 sound permutation played-bitmask reader (21FED0).
// Pure logic: resolves the active sound class flags; when permutation history
// is enabled and the pitch range has > 1 permutation, copies ceil(count/8)
// bytes from the gestalt played-bitmask table into a 32-bit return word.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_perm_read_played_mask {

inline constexpr std::uint32_t sound_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t sound_class_stride = 0x5cu;
inline constexpr std::uint8_t disable_history_shift = 5u;
inline constexpr std::uint8_t disable_history_mask = 1u;
inline constexpr std::uint16_t min_multi_perm_count = 1u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct SoundGlobals {
    std::uint8_t reserved[0xc0];
    std::uint32_t classes_block_count;
    std::uint32_t classes_block_ptr;
};
static_assert(offsetof(SoundGlobals, classes_block_count) == 0xc0u);
static_assert(offsetof(SoundGlobals, classes_block_ptr) == 0xc4u);

struct ClassesBlockEntry {
    std::uint32_t reserved;
    std::uint32_t tag_datum;
};
static_assert(offsetof(ClassesBlockEntry, tag_datum) == 0x4u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct SoundClassesDef {
    std::uint32_t reserved;
    std::uint32_t entries_ptr;
};
static_assert(offsetof(SoundClassesDef, entries_ptr) == 0x4u);

struct SoundClassEntry {
    std::uint8_t reserved[0xa];
    std::uint8_t flags;
};
static_assert(offsetof(SoundClassEntry, flags) == 0xau);

struct SoundDefHeader {
    std::uint16_t reserved;
    std::uint8_t sound_class;
};
static_assert(offsetof(SoundDefHeader, sound_class) == 0x2u);

struct PitchRangeEntry {
    std::uint8_t reserved0[0x6];
    std::uint16_t bit_offset;
    std::uint16_t first_permutation;
    std::uint16_t permutation_count;
};
static_assert(offsetof(PitchRangeEntry, bit_offset) == 0x6u);
static_assert(offsetof(PitchRangeEntry, permutation_count) == 0xau);

struct SoundGestalt {
    std::uint8_t reserved[0x3c];
    std::uint32_t played_bitmasks_ptr;
};
static_assert(offsetof(SoundGestalt, played_bitmasks_ptr) == 0x3cu);

namespace sound_perm_read_played_mask {

enum class Access : unsigned {
    sound_globals_read,
    classes_count_read,
    local_mask_zero_write,
    classes_block_ptr_read,
    classes_tag_datum_read,
    tag_instances_read,
    classes_def_ptr_read,
    arg_sound_def_read,
    sound_class_index_read,
    class_entries_ptr_read,
    class_flags_read,
    perm_count_read,
    bit_offset_read,
    sound_gestalt_read,
    bitmasks_base_read,
    copy_dword_read,
    copy_dword_write,
    copy_byte_read,
    copy_byte_write,
    local_mask_result_read,
};

enum class Outcome : unsigned {
    history_disabled_nonzero_block,
    history_disabled_zero_block,
    single_or_empty_perm,
    copied_mask_bytes,
    copied_mask_dwords,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ecx();
    const std::uint32_t globals = memory.load32(sound_globals_read, sound_globals_global);
    frame.push_esi();
    const std::uint32_t block_count = memory.load32(classes_count_read, globals + offsetof(SoundGlobals, classes_block_count));
    const bool has_block = frame.zero_eax_check_block(block_count);
    memory.store32(local_mask_zero_write, frame.esp_off(0x4u), 0u);
    const std::uint32_t block_ptr = has_block
        ? memory.load32(classes_block_ptr_read, globals + offsetof(SoundGlobals, classes_block_ptr))
        : frame.zero_block_ptr();

    const std::uint32_t tag_datum = memory.load32(classes_tag_datum_read, block_ptr + offsetof(ClassesBlockEntry, tag_datum));
    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_entry_offset(tag_datum);
    const std::uint32_t classes_def = memory.load32(classes_def_ptr_read, tag_base + tag_off + offsetof(TagInstance, definition_ptr));

    const std::uint32_t sound_def = memory.load32(arg_sound_def_read, frame.esp_off(0xcu));
    const std::uint8_t raw_class = memory.load8(sound_class_index_read, sound_def + offsetof(SoundDefHeader, sound_class));
    const std::uint32_t entries_ptr = memory.load32(class_entries_ptr_read, classes_def + offsetof(SoundClassesDef, entries_ptr));
    const std::uint32_t class_off = frame.sound_class_offset(raw_class);
    const std::uint8_t flags_byte = memory.load8(class_flags_read, entries_ptr + class_off + offsetof(SoundClassEntry, flags));

    if (frame.is_history_disabled(flags_byte)) {
        frame.finish(false);
        return has_block ? Outcome::history_disabled_nonzero_block : Outcome::history_disabled_zero_block;
    }

    const std::uint32_t pitch_range = frame.pitch_range_ptr();
    const std::uint16_t perm_count = memory.load16(perm_count_read, pitch_range + offsetof(PitchRangeEntry, permutation_count));
    if (frame.is_perm_count_le_one(perm_count)) {
        frame.finish(false);
        return Outcome::single_or_empty_perm;
    }

    const std::uint16_t bit_off = memory.load16(bit_offset_read, pitch_range + offsetof(PitchRangeEntry, bit_offset));
    const std::uint32_t gestalt = memory.load32(sound_gestalt_read, sound_gestalt_global);
    const std::uint32_t byte_count = frame.compute_byte_count_and_push_edi(perm_count);
    const std::uint32_t base = memory.load32(bitmasks_base_read, gestalt + offsetof(SoundGestalt, played_bitmasks_ptr));
    const std::uint32_t dword_count = frame.prepare_copy_dwords(bit_off, base, byte_count);
    for (std::uint32_t i = 0u; i < dword_count; ++i) {
        const std::uint32_t val = memory.load32(copy_dword_read, frame.esi_reg());
        memory.store32(copy_dword_write, frame.edi_reg(), val);
        frame.step_dword();
    }
    const std::uint32_t tail_bytes = frame.prepare_copy_bytes();
    for (std::uint32_t i = 0u; i < tail_bytes; ++i) {
        const std::uint8_t val = memory.load8(copy_byte_read, frame.esi_reg());
        memory.store8(copy_byte_write, frame.edi_reg(), val);
        frame.step_byte();
    }
    (void)memory.load32(local_mask_result_read, frame.esp_off(0x8u));
    frame.finish(true);
    return dword_count ? Outcome::copied_mask_dwords : Outcome::copied_mask_bytes;
}

} // namespace sound_perm_read_played_mask
} // namespace halo2::native_sound_perm_read_played_mask
