#pragma once
// Native TU1.5 sound channel rebind helper, entered at 12B1C0
// (source_sound_binding_tu15_generated.cpp): locates the channel entry for
// datum EAX in [0x4F2C4C]+0x44 (stride 0xBC), unbinds its current chunk via
// direct 129470(ECX = channel_ptr), and writes the four stack arguments
// (sound_tag_datum +0x0C, pitch_range +0x9C, permutation +0x9D, chunk +0x9E),
// returning RET 16.
//
//   sound_channel_rebind::rebind   12B1C0(EAX = channel_datum, 4 stack args, RET 16) -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channel_rebind {
using native_object_update::at;

inline constexpr std::uint32_t sound_channels_array_global = 0x4f2c4cu;
inline constexpr std::uint32_t channels_array_data_offset = 0x44u;
inline constexpr std::uint32_t sound_channel_stride = 0xbcu;
inline constexpr std::uint32_t channel_unbind_target = 0x129470u;

struct SoundChannelBindingLayout {
    std::uint8_t pad0[0xcu];
    std::uint32_t sound_tag_datum;
    std::uint8_t pad1[0x8cu];
    std::uint8_t pitch_range_offset;
    std::uint8_t permutation_offset;
    std::uint16_t chunk_offset;
};
static_assert(offsetof(SoundChannelBindingLayout, sound_tag_datum) == 0xcu);
static_assert(offsetof(SoundChannelBindingLayout, pitch_range_offset) == 0x9cu);
static_assert(offsetof(SoundChannelBindingLayout, permutation_offset) == 0x9du);
static_assert(offsetof(SoundChannelBindingLayout, chunk_offset) == 0x9eu);

namespace sound_channel_rebind {
enum class Access {
    channels_array_ptr,
    channels_data_base,
    arg_sound_tag,
    arg_pitch_range,
    store_sound_tag,
    arg_permutation,
    store_pitch_range,
    arg_chunk,
    store_permutation,
    store_chunk,
};

enum class Outcome {
    rebound,
};

template<class Memory, class Frame>
Outcome rebind(Memory &memory, Frame &frame, std::uint32_t channel_datum) {
    using enum Access;
    const std::uint32_t arr = memory.load32(channels_array_ptr, sound_channels_array_global);
    const std::uint32_t base = memory.load32(channels_data_base, at(arr, channels_array_data_offset));
    const std::uint32_t channel = frame.compute_channel_ptr(channel_datum, base);
    const std::uint32_t live_channel = frame.call_unbind(channel);

    const std::uint32_t new_tag = memory.load32(arg_sound_tag, frame.arg_addr(0x4u));
    const std::uint32_t new_pr = memory.load8(arg_pitch_range, frame.arg_addr(0x8u));
    memory.store32(store_sound_tag, at(live_channel, offsetof(SoundChannelBindingLayout, sound_tag_datum)), new_tag);
    const std::uint32_t new_perm = memory.load8(arg_permutation, frame.arg_addr(0xcu));
    memory.store8(store_pitch_range, at(live_channel, offsetof(SoundChannelBindingLayout, pitch_range_offset)), new_pr);
    const std::uint32_t new_chunk = memory.load16(arg_chunk, frame.arg_addr(0x10u));
    memory.store8(store_permutation, at(live_channel, offsetof(SoundChannelBindingLayout, permutation_offset)), new_perm);
    memory.store16(store_chunk, at(live_channel, offsetof(SoundChannelBindingLayout, chunk_offset)), new_chunk);
    return Outcome::rebound;
}
} // namespace sound_channel_rebind
} // namespace halo2::native_sound_channel_rebind
