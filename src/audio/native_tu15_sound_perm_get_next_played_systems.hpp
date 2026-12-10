#pragma once
// Native TU1.5 sound permutation next-played index reader (21FDE0).
// Pure logic: resolves the active sound class definition; if bit 5 (disable
// permutation history) is clear, returns sign-extended pitch_range+0x5, else -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_perm_get_next_played {

inline constexpr std::uint32_t sound_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t sound_class_stride = 0x5cu;
inline constexpr std::uint8_t disable_history_shift = 5u;
inline constexpr std::uint8_t disable_history_mask = 1u;
inline constexpr std::uint32_t invalid_perm_index = 0xffffffffu;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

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

struct PitchRangeHistory {
    std::uint32_t reserved;
    std::uint8_t last_played;
    std::uint8_t next_played;
};
static_assert(offsetof(PitchRangeHistory, next_played) == 0x5u);

namespace sound_perm_get_next_played {

enum class Access : unsigned {
    sound_globals_read,
    classes_count_read,
    classes_block_ptr_read,
    classes_tag_datum_read,
    tag_instances_read,
    classes_def_ptr_read,
    arg_sound_def_read,
    sound_class_index_read,
    class_entries_ptr_read,
    class_flags_read,
    arg_pitch_range_read,
    next_played_read,
};

enum class Outcome : unsigned {
    history_disabled_nonzero_block,
    history_disabled_zero_block,
    read_nonzero_block,
    read_zero_block,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t globals = memory.load32(sound_globals_read, sound_globals_global);
    const std::uint32_t block_count = memory.load32(classes_count_read, globals + offsetof(SoundGlobals, classes_block_count));
    const bool has_block = frame.has_classes_block(block_count);
    const std::uint32_t block_ptr = has_block
        ? memory.load32(classes_block_ptr_read, globals + offsetof(SoundGlobals, classes_block_ptr))
        : frame.zero_block_ptr();

    const std::uint32_t tag_datum = memory.load32(classes_tag_datum_read, block_ptr + offsetof(ClassesBlockEntry, tag_datum));
    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_entry_offset(tag_datum);
    const std::uint32_t classes_def = memory.load32(classes_def_ptr_read, tag_base + tag_off + offsetof(TagInstance, definition_ptr));

    const std::uint32_t sound_def = memory.load32(arg_sound_def_read, frame.esp_off(0x8u));
    const std::uint8_t raw_class = memory.load8(sound_class_index_read, sound_def + offsetof(SoundDefHeader, sound_class));
    const std::uint32_t entries_ptr = memory.load32(class_entries_ptr_read, classes_def + offsetof(SoundClassesDef, entries_ptr));
    const std::uint32_t class_off = frame.sound_class_offset(raw_class);
    const std::uint8_t flags_byte = memory.load8(class_flags_read, entries_ptr + class_off + offsetof(SoundClassEntry, flags));

    if (frame.is_history_disabled(flags_byte)) {
        frame.finish_disabled();
        return has_block ? Outcome::history_disabled_nonzero_block : Outcome::history_disabled_zero_block;
    }

    const std::uint32_t pitch_range = memory.load32(arg_pitch_range_read, frame.esp_off(0x4u));
    (void)memory.load8(next_played_read, pitch_range + offsetof(PitchRangeHistory, next_played));
    frame.finish_read();
    return has_block ? Outcome::read_nonzero_block : Outcome::read_zero_block;
}

} // namespace sound_perm_get_next_played
} // namespace halo2::native_sound_perm_get_next_played
