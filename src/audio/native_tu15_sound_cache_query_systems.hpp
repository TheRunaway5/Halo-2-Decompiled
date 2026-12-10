#pragma once
// Native TU1.5 sound cache readiness query, entered at 1296E0
// (source_sound_cache_query_tu15_generated.cpp): looks up a sound tag
// definition from EAX via tag instances (0x4F0414), checks format/class bytes
// (+5 and +4) and the optional cache pointer at 0x48B8FC, checks pitch-range
// count (+0x0A), and validates the first pitch range's permutation count
// word (+0x0A of stride-12 entry in [0x52D664]+0x24) is non-zero.
//
//   sound_cache_query::is_ready   1296E0(EAX = sound_datum) -> EAX (0 or 1)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_cache_query {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t sound_cache_ptr_global = 0x48b8fcu;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t gestalt_pitch_ranges_offset = 0x24u;
inline constexpr std::uint32_t pitch_range_stride = 0xcu;
inline constexpr std::uint32_t pitch_range_perm_count_offset = 0xau;

inline constexpr std::uint8_t format_streamed = 0x1u;
inline constexpr std::uint8_t mode_cached = 0x2u;

struct SoundTagLayout {
    std::uint8_t pad0[0x4u];
    std::uint8_t cache_mode;
    std::uint8_t format_type;
    std::uint8_t pad1[0x2u];
    std::int16_t first_pitch_range;
    std::uint8_t pitch_range_count;
};
static_assert(offsetof(SoundTagLayout, cache_mode) == 0x4u);
static_assert(offsetof(SoundTagLayout, format_type) == 0x5u);
static_assert(offsetof(SoundTagLayout, first_pitch_range) == 0x8u);
static_assert(offsetof(SoundTagLayout, pitch_range_count) == 0xau);

namespace sound_cache_query {
enum class Access {
    tag_instances,
    sound_def_ptr,
    format_type,
    cache_mode_streamed,
    cache_mode_other,
    sound_cache_ptr,
    pitch_range_count,
    first_pitch_range,
    sound_gestalt_ptr,
    pitch_ranges_data,
    perm_count_word,
};

enum class Outcome {
    not_cached_false,
    no_cache_ptr_false,
    zero_pitch_ranges_false,
    zero_perms_false,
    ready_streamed_non2,
    ready_cached_mode2,
};

template<class Memory, class Frame>
Outcome is_ready(Memory &memory, Frame &frame, std::uint32_t sound_datum) {
    using enum Access;
    const std::uint32_t instances = memory.load32(tag_instances, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_offset(sound_datum);
    const std::uint32_t sound_def = memory.load32(sound_def_ptr, instances + tag_off + tag_instance_def_offset);

    const std::uint32_t fmt = memory.load8(format_type, at(sound_def, offsetof(SoundTagLayout, format_type)));
    frame.set_cl_mode_cached();
    bool via_streamed_non2 = false;
    if ((fmt & 0xffu) == format_streamed) {
        const std::uint32_t m1 = memory.load8(cache_mode_streamed, at(sound_def, offsetof(SoundTagLayout, cache_mode)));
        if ((m1 & 0xffu) != mode_cached) {
            via_streamed_non2 = true;
        }
    }
    if (!via_streamed_non2) {
        const std::uint32_t m2 = memory.load8(cache_mode_other, at(sound_def, offsetof(SoundTagLayout, cache_mode)));
        if ((m2 & 0xffu) != mode_cached) {
            frame.return_zero();
            return Outcome::not_cached_false;
        }
        const std::uint32_t cache_ptr = memory.load32(sound_cache_ptr, sound_cache_ptr_global);
        if (cache_ptr == 0u) {
            frame.return_zero();
            return Outcome::no_cache_ptr_false;
        }
    }

    const std::uint32_t pr_count = memory.load8(pitch_range_count, at(sound_def, offsetof(SoundTagLayout, pitch_range_count)));
    if ((pr_count & 0xffu) == 0u) {
        frame.return_zero();
        return Outcome::zero_pitch_ranges_false;
    }

    const std::uint32_t pr_idx = widen16(memory.load16(first_pitch_range, at(sound_def, offsetof(SoundTagLayout, first_pitch_range))));
    const std::uint32_t scaled_idx = frame.compute_range_offset(pr_idx);
    const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
    const std::uint32_t ranges = memory.load32(pitch_ranges_data, at(gestalt, gestalt_pitch_ranges_offset));
    const std::uint32_t perms = memory.load16(perm_count_word, ranges + scaled_idx + pitch_range_perm_count_offset);
    if ((perms & 0xffffu) == 0u) {
        frame.return_zero();
        return Outcome::zero_perms_false;
    }
    frame.return_one();
    return via_streamed_non2 ? Outcome::ready_streamed_non2 : Outcome::ready_cached_mode2;
}
} // namespace sound_cache_query
} // namespace halo2::native_sound_cache_query
