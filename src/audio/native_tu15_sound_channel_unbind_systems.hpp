#pragma once
// Native TU1.5 sound channel chunk unbinder, entered at 129470
// (source_sound_binding_tu15_generated.cpp, source_multiplayer_engines):
// checks bit 1 of channel[+4]; if set, resolves channel's sound tag (+0x0C)
// through [0x4F0414] and the sound gestalt [0x52D664] (pitch ranges +0x24
// stride 12, permutations +0x2C stride 16, chunks +0x44 stride 12) using
// channel offsets +0x9C/+0x9D/+0x9E to locate the cache datum, decrements its
// byte refcount at +4 in [0x50EBDC]+0x44 (stride 16), and clears bit 1 of
// channel[+4].
//
//   sound_channel_unbind::unbind   129470(ECX = channel_ptr) -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channel_unbind {
using native_object_update::at;
using native_object_update::widen16;
using native_object_update::widen8;

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t sound_cache_array_global = 0x50ebdcu;
inline constexpr std::uint32_t cache_array_data_offset = 0x44u;
inline constexpr std::uint8_t channel_clear_bound_mask = 0xfdu;

struct SoundChannelLayout {
    std::uint32_t pad0;
    std::uint8_t flags;
    std::uint8_t pad1[0x7u];
    std::uint32_t sound_tag_datum;
    std::uint8_t pad2[0x8cu];
    std::int8_t pitch_range_offset;
    std::int8_t permutation_offset;
    std::int16_t chunk_offset;
};
static_assert(offsetof(SoundChannelLayout, flags) == 0x4u);
static_assert(offsetof(SoundChannelLayout, sound_tag_datum) == 0xcu);
static_assert(offsetof(SoundChannelLayout, pitch_range_offset) == 0x9cu);
static_assert(offsetof(SoundChannelLayout, permutation_offset) == 0x9du);
static_assert(offsetof(SoundChannelLayout, chunk_offset) == 0x9eu);

struct SoundTagLayout {
    std::uint8_t pad0[0x8u];
    std::int16_t first_pitch_range;
};
static_assert(offsetof(SoundTagLayout, first_pitch_range) == 0x8u);

struct SoundGestaltLayout {
    std::uint8_t pad0[0x24u];
    std::uint32_t pitch_ranges_ptr;
    std::uint32_t pad1;
    std::uint32_t permutations_ptr;
    std::uint8_t pad2[0x14u];
    std::uint32_t chunks_ptr;
};
static_assert(offsetof(SoundGestaltLayout, pitch_ranges_ptr) == 0x24u);
static_assert(offsetof(SoundGestaltLayout, permutations_ptr) == 0x2cu);
static_assert(offsetof(SoundGestaltLayout, chunks_ptr) == 0x44u);

namespace sound_channel_unbind {
enum class Access {
    channel_flags_test,
    channel_sound_datum,
    tag_instances_ptr,
    sound_def_ptr,
    first_pitch_range,
    channel_pr_offset,
    sound_gestalt_ptr,
    pitch_ranges_ptr,
    first_permutation,
    channel_perm_offset,
    permutations_ptr,
    chunks_ptr,
    first_chunk,
    channel_chunk_offset,
    cache_datum,
    sound_cache_array_ptr,
    cache_data_base,
    cache_refcount_read,
    cache_refcount_write,
    channel_flags_rmw_read,
    channel_flags_rmw_write,
};

enum class Outcome {
    not_bound,
    unbound,
};

template<class Memory, class Frame>
Outcome unbind(Memory &memory, Frame &frame, std::uint32_t channel) {
    using enum Access;
    const std::uint32_t flags = memory.load8(channel_flags_test, at(channel, offsetof(SoundChannelLayout, flags)));
    if (!frame.test_bound_bit(flags)) {
        return Outcome::not_bound;
    }

    const std::uint32_t tag_datum = memory.load32(channel_sound_datum, at(channel, offsetof(SoundChannelLayout, sound_tag_datum)));
    const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_offset(tag_datum);
    const std::uint32_t sound_def = memory.load32(sound_def_ptr, tag_off + instances + tag_instance_def_offset);

    const std::uint32_t first_pr = widen16(memory.load16(first_pitch_range, at(sound_def, offsetof(SoundTagLayout, first_pitch_range))));
    const std::uint32_t pr_off = widen8(memory.load8(channel_pr_offset, at(channel, offsetof(SoundChannelLayout, pitch_range_offset))));
    const std::uint32_t pr_idx = frame.add_eax_edx(first_pr, pr_off);
    const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
    const std::uint32_t pr_byte_off = frame.mul12_offset(pr_idx);

    frame.push_esi();
    const std::uint32_t pitch_ranges = memory.load32(pitch_ranges_ptr, at(gestalt, offsetof(SoundGestaltLayout, pitch_ranges_ptr)));
    const std::uint32_t first_perm = widen16(memory.load16(first_permutation, pitch_ranges + pr_byte_off + 0x8u));
    const std::uint32_t perm_off = widen8(memory.load8(channel_perm_offset, at(channel, offsetof(SoundChannelLayout, permutation_offset))));
    const std::uint32_t perm_idx = frame.add_eax_esi(first_perm, perm_off);

    const std::uint32_t perms = memory.load32(permutations_ptr, at(gestalt, offsetof(SoundGestaltLayout, permutations_ptr)));
    const std::uint32_t chunks = memory.load32(chunks_ptr, at(gestalt, offsetof(SoundGestaltLayout, chunks_ptr)));
    const std::uint32_t perm_byte_off = frame.shl4_offset(perm_idx);
    const std::uint32_t first_chk = widen16(memory.load16(first_chunk, perm_byte_off + perms + 0xcu));
    const std::uint32_t chk_off = widen16(memory.load16(channel_chunk_offset, at(channel, offsetof(SoundChannelLayout, chunk_offset))));
    const std::uint32_t chk_idx = frame.add_eax_esi(first_chk, chk_off);
    const std::uint32_t chk_byte_off = frame.mul12_offset(chk_idx);
    const std::uint32_t cdatum = memory.load32(cache_datum, chunks + chk_byte_off + 0x8u);

    const std::uint32_t cache_arr = memory.load32(sound_cache_array_ptr, sound_cache_array_global);
    const std::uint32_t cache_base = memory.load32(cache_data_base, at(cache_arr, cache_array_data_offset));
    const std::uint32_t cache_off = frame.cache_entry_offset(cdatum);
    const std::uint32_t refc = memory.load8(cache_refcount_read, cache_off + cache_base + 0x4u);
    const std::uint32_t entry_ptr = frame.add_eax_esi(cache_off, cache_base);
    const std::uint32_t next_refc = frame.dec_refcount(refc);
    memory.store8(cache_refcount_write, at(entry_ptr, 0x4u), next_refc);

    const std::uint32_t cur_flags = memory.load8(channel_flags_rmw_read, at(channel, offsetof(SoundChannelLayout, flags)));
    const std::uint32_t new_flags = frame.clear_bound_bit(cur_flags);
    memory.store8(channel_flags_rmw_write, at(channel, offsetof(SoundChannelLayout, flags)), new_flags);
    frame.pop_esi();
    return Outcome::unbound;
}
} // namespace sound_channel_unbind
} // namespace halo2::native_sound_channel_unbind
