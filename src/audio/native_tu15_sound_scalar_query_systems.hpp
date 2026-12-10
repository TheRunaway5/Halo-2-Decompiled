#pragma once
// Native TU1.5 sound minimum distance scalar query, entered at 127B20
// (source_sound_scalar_tu15_generated.cpp): checks channel override flag bit 3
// at [ECX]; if set returns float [ECX+0x38] in XMM0. Otherwise resolves sound
// tag EAX via [0x4F0414]; if sound_def[+1] bit 3 is set, looks up sound class
// entry via direct 228220(int8 [sound_def+2]) and returns [class_entry+0x1C];
// else reads scale entry [int16 [sound_def+6] * 0x38 + [[0x52D664]+4] + 4].
//
//   sound_scalar_query::min_distance   127B20(EAX = sound_datum, ECX = override_ptr) -> XMM0
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_scalar_query {
using native_object_update::at;
using native_object_update::widen16;
using native_object_update::widen8;

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t gestalt_scales_ptr_offset = 0x4u;
inline constexpr std::uint32_t scale_entry_stride = 0x38u;
inline constexpr std::uint32_t sound_class_lookup_target = 0x228220u;

struct SoundOverrideLayout {
    std::uint8_t flags;
    std::uint8_t pad0[0x37u];
    std::uint32_t override_scalar_bits;
};
static_assert(offsetof(SoundOverrideLayout, flags) == 0x0u);
static_assert(offsetof(SoundOverrideLayout, override_scalar_bits) == 0x38u);

struct SoundTagLayout {
    std::uint8_t pad0;
    std::uint8_t flags_byte;
    std::int8_t sound_class;
    std::uint8_t pad1[0x3u];
    std::int16_t scale_index;
};
static_assert(offsetof(SoundTagLayout, flags_byte) == 0x1u);
static_assert(offsetof(SoundTagLayout, sound_class) == 0x2u);
static_assert(offsetof(SoundTagLayout, scale_index) == 0x6u);

struct SoundClassEntryLayout {
    std::uint8_t pad0[0x1cu];
    std::uint32_t default_scalar_bits;
};
static_assert(offsetof(SoundClassEntryLayout, default_scalar_bits) == 0x1cu);

struct SoundScaleEntryLayout {
    std::uint32_t pad0;
    std::uint32_t scalar_bits;
};
static_assert(offsetof(SoundScaleEntryLayout, scalar_bits) == 0x4u);

namespace sound_scalar_query {
enum class Access {
    override_flags,
    override_scalar,
    tag_instances_ptr,
    sound_def_ptr,
    sound_flags_byte,
    sound_class_byte,
    class_scalar,
    scale_index_word,
    sound_gestalt_ptr,
    scales_base_ptr,
    scale_scalar,
};

enum class Outcome {
    channel_override,
    class_default,
    gestalt_scale,
};

template<class Memory, class Frame>
Outcome min_distance(Memory &memory, Frame &frame, std::uint32_t sound_datum, std::uint32_t override_ptr) {
    using enum Access;
    const std::uint32_t ov_flags = memory.load8(override_flags, at(override_ptr, offsetof(SoundOverrideLayout, flags)));
    if (frame.test_override_bit(ov_flags)) {
        frame.load_xmm0(memory.load32(override_scalar, at(override_ptr, offsetof(SoundOverrideLayout, override_scalar_bits))));
        return Outcome::channel_override;
    }

    const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_offset(sound_datum);
    const std::uint32_t sound_def = memory.load32(sound_def_ptr, tag_off + instances + tag_instance_def_offset);
    const std::uint32_t sflags = memory.load8(sound_flags_byte, at(sound_def, offsetof(SoundTagLayout, flags_byte)));
    if (frame.test_class_default_bit(sflags)) {
        (void)memory.load8(sound_class_byte, at(sound_def, offsetof(SoundTagLayout, sound_class)));
        const std::uint32_t class_entry = frame.call_sound_class_lookup();
        frame.load_xmm0(memory.load32(class_scalar, at(class_entry, offsetof(SoundClassEntryLayout, default_scalar_bits))));
        return Outcome::class_default;
    }

    const std::uint32_t scale_idx = widen16(memory.load16(scale_index_word, at(sound_def, offsetof(SoundTagLayout, scale_index))));
    const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
    const std::uint32_t scale_off = frame.scale_offset(scale_idx);
    const std::uint32_t scales_base = memory.load32(scales_base_ptr, at(gestalt, gestalt_scales_ptr_offset));
    frame.load_xmm0(memory.load32(scale_scalar, scale_off + scales_base + offsetof(SoundScaleEntryLayout, scalar_bits)));
    return Outcome::gestalt_scale;
}
} // namespace sound_scalar_query
} // namespace halo2::native_sound_scalar_query
