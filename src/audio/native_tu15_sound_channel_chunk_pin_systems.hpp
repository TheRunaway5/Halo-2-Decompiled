#pragma once
// Native TU1.5 sound channel chunk pin helper (1293F0).
// When bit 1 of channel->flags (+0x04) is clear, sets bit 1, resolves the
// gestalt chunk entry (pitch_range -> permutation -> chunk) via 0x4F0414 and
// 0x52D664, and calls direct run_21f260(-1, chunk_ptr, 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channel_chunk_pin {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t chunk_readiness_target = 0x21f260u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t pin_request_flags = 4u;
inline constexpr std::uint8_t channel_pinned_bit = 0x02u;

struct SoundChannelLayout {
    std::byte pad_00[0x04u];
    std::uint8_t flags;             // +0x04
    std::byte pad_05[0x07u];
    std::uint32_t sound_tag_datum;  // +0x0c
    std::byte pad_10[0x8cu];
    std::int8_t pitch_range_offset; // +0x9c
    std::int8_t permutation_offset; // +0x9d
    std::int16_t chunk_offset;      // +0x9e
};
static_assert(offsetof(SoundChannelLayout, flags) == 0x04u);
static_assert(offsetof(SoundChannelLayout, sound_tag_datum) == 0x0cu);
static_assert(offsetof(SoundChannelLayout, pitch_range_offset) == 0x9cu);
static_assert(offsetof(SoundChannelLayout, permutation_offset) == 0x9du);
static_assert(offsetof(SoundChannelLayout, chunk_offset) == 0x9eu);

struct SoundGestaltLayout {
    std::byte pad_00[0x24u];
    std::uint32_t pitch_ranges; // +0x24
    std::byte pad_28[0x04u];
    std::uint32_t permutations; // +0x2c
    std::byte pad_30[0x14u];
    std::uint32_t chunks;       // +0x44
};
static_assert(offsetof(SoundGestaltLayout, pitch_ranges) == 0x24u);
static_assert(offsetof(SoundGestaltLayout, permutations) == 0x2cu);
static_assert(offsetof(SoundGestaltLayout, chunks) == 0x44u);

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}
inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_channel_chunk_pin {
    enum class Access : unsigned {
        channel_flags_read,
        channel_flags_rmw_read,
        channel_flags_rmw_write,
        sound_tag_datum_read,
        tag_instances_ptr,
        sound_tag_def_read,
        base_pitch_range_read,
        pitch_range_off_read,
        sound_gestalt_ptr,
        pitch_ranges_data_read,
        base_perm_read,
        perm_off_read,
        chunk_off_read,
        perms_data_read,
        chunks_data_read,
        base_chunk_read,
    };

    enum class Outcome : unsigned {
        already_pinned,
        pinned_chunk,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t channel) {
        using enum Access;

        const std::uint32_t fl = memory.load8(
            channel_flags_read, at(channel, offsetof(SoundChannelLayout, flags)));
        if (frame.test_bit1_set(fl)) {
            frame.return_only();
            return Outcome::already_pinned;
        }

        const std::uint32_t cur_fl = memory.load8(
            channel_flags_rmw_read, at(channel, offsetof(SoundChannelLayout, flags)));
        memory.store8(channel_flags_rmw_write, at(channel, offsetof(SoundChannelLayout, flags)),
                      frame.or_bit1(cur_fl));

        const std::uint32_t tag_datum = memory.load32(
            sound_tag_datum_read, at(channel, offsetof(SoundChannelLayout, sound_tag_datum)));
        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t tag_off = frame.compute_tag_offset(tag_datum);
        const std::uint32_t tag_def = memory.load32(sound_tag_def_read, tag_off + tags + 8u);

        const std::uint32_t base_pr = widen16(memory.load16(base_pitch_range_read, tag_def + 8u));
        const std::uint32_t pr_off = widen8(memory.load8(
            pitch_range_off_read, at(channel, offsetof(SoundChannelLayout, pitch_range_offset))));
        const std::uint32_t pr_idx = frame.add_ecx(base_pr, pr_off);

        const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
        frame.push_esi();
        const std::uint32_t pr_data = memory.load32(
            pitch_ranges_data_read, at(gestalt, offsetof(SoundGestaltLayout, pitch_ranges)));
        const std::uint32_t pr_w = frame.mul3_ecx(pr_idx);
        const std::uint32_t base_perm = widen16(memory.load16(base_perm_read, pr_data + pr_w * 4u + 8u));
        const std::uint32_t perm_off = widen8(memory.load8(
            perm_off_read, at(channel, offsetof(SoundChannelLayout, permutation_offset))));
        const std::uint32_t chunk_off = widen16(memory.load16(
            chunk_off_read, at(channel, offsetof(SoundChannelLayout, chunk_offset))));
        const std::uint32_t perm_idx = frame.add_ecx(base_perm, perm_off);

        const std::uint32_t perms_data = memory.load32(
            perms_data_read, at(gestalt, offsetof(SoundGestaltLayout, permutations)));
        const std::uint32_t chunks_data = memory.load32(
            chunks_data_read, at(gestalt, offsetof(SoundGestaltLayout, chunks)));
        const std::uint32_t perm_byte_off = frame.shl4_ecx(perm_idx);
        const std::uint32_t base_chunk = widen16(memory.load16(base_chunk_read, perm_byte_off + perms_data + 0xcu));
        const std::uint32_t chunk_idx = frame.add_ecx(base_chunk, chunk_off);
        const std::uint32_t chunk_w = frame.mul3_ecx(chunk_idx);

        frame.call_pin_chunk(chunks_data + chunk_w * 4u);
        return Outcome::pinned_chunk;
    }
};

} // namespace halo2::native_sound_channel_chunk_pin
