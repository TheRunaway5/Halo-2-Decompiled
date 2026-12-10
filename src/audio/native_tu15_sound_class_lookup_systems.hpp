#pragma once
// Native TU1.5 sound class entry lookup, entered at 228220
// (source_sound_scalar_tu15_generated.cpp, source_loop_combined_publication,
// source_sound_gain, source_map_world_support): reads the globals tag
// ([0x4ECC1C]), dereferences its sound_globals block (+0xC0/+0xC4) to get the
// sound_classes tag datum (+4), resolves it via [0x4F0414], and indexes its
// class block (+4, stride 0x5C) by int16 [ESP+4] (RET 4).
//
//   sound_class_lookup::find   228220([ESP+4] = class_index) -> EAX (class_entry_ptr)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_class_lookup {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t globals_tag_ptr_addr = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t sound_class_entry_stride = 0x5cu;

struct GlobalsTagSoundLayout {
    std::uint8_t pad0[0xc0u];
    std::uint32_t sound_globals_count;
    std::uint32_t sound_globals_ptr;
};
static_assert(offsetof(GlobalsTagSoundLayout, sound_globals_count) == 0xc0u);
static_assert(offsetof(GlobalsTagSoundLayout, sound_globals_ptr) == 0xc4u);

struct SoundGlobalsEntryLayout {
    std::uint32_t pad0;
    std::uint32_t sound_classes_tag_datum;
};
static_assert(offsetof(SoundGlobalsEntryLayout, sound_classes_tag_datum) == 0x4u);

struct SoundClassesDefLayout {
    std::uint32_t count;
    std::uint32_t classes_ptr;
};
static_assert(offsetof(SoundClassesDefLayout, classes_ptr) == 0x4u);

namespace sound_class_lookup {
enum class Access {
    globals_tag_ptr,
    sound_globals_count,
    sound_globals_ptr,
    sound_classes_datum,
    tag_instances_ptr,
    sound_classes_def_ptr,
    class_index_arg,
    classes_block_ptr,
};

enum class Outcome {
    has_sound_globals,
    null_sound_globals,
};

template<class Memory, class Frame>
Outcome find(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t globals = memory.load32(globals_tag_ptr, globals_tag_ptr_addr);
    const std::uint32_t sg_count = memory.load32(sound_globals_count, at(globals, offsetof(GlobalsTagSoundLayout, sound_globals_count)));
    std::uint32_t sg_ptr;
    Outcome outcome;
    if (frame.test_non_zero(sg_count)) {
        outcome = Outcome::has_sound_globals;
        sg_ptr = memory.load32(sound_globals_ptr, at(globals, offsetof(GlobalsTagSoundLayout, sound_globals_ptr)));
    } else {
        outcome = Outcome::null_sound_globals;
        sg_ptr = frame.zero_sg_ptr();
    }
    const std::uint32_t classes_datum = memory.load32(sound_classes_datum, at(sg_ptr, offsetof(SoundGlobalsEntryLayout, sound_classes_tag_datum)));
    const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_offset(classes_datum);
    const std::uint32_t classes_def = memory.load32(sound_classes_def_ptr, tag_off + instances + tag_instance_def_offset);
    const std::uint32_t class_idx = widen16(memory.load16(class_index_arg, frame.class_index_arg_addr()));
    const std::uint32_t classes_base = memory.load32(classes_block_ptr, at(classes_def, offsetof(SoundClassesDefLayout, classes_ptr)));
    frame.compute_entry_ptr(class_idx, classes_base);
    return outcome;
}
} // namespace sound_class_lookup
} // namespace halo2::native_sound_class_lookup
