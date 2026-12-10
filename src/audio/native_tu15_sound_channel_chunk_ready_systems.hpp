#pragma once
// Native TU1.5 sound channel chunk readiness check (128970).
// Resolves the sound channel's gestalt chunk entry, calls run_21f260(tag_datum,
// chunk_ptr, 2) to request/check readiness, pins the channel via run_1293f0
// whenever (status & 3) != 0, and returns ((status >> 1) & 1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channel_chunk_ready {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t ensure_ready_target = 0x21f260u;
inline constexpr std::uint32_t pin_channel_target = 0x1293f0u;
inline constexpr std::uint32_t load_request_flags = 2u;
inline constexpr std::uint8_t status_pin_mask = 0x03u;
inline constexpr std::uint32_t status_ready_shift = 1u;
inline constexpr std::uint32_t status_ready_mask = 1u;

struct SoundChannelLayout {
    std::byte pad_00[0x0cu];
    std::uint32_t sound_tag_datum;  // +0x0c
    std::byte pad_10[0x8cu];
    std::int8_t pitch_range_offset; // +0x9c
    std::int8_t permutation_offset; // +0x9d
    std::int16_t chunk_offset;      // +0x9e
};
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

struct sound_channel_chunk_ready {
    enum class Access : unsigned {
        tag_instances_ptr,
        channel_arg_read,
        sound_tag_datum_read,
        sound_tag_def_read,
        base_pitch_range_read,
        pitch_range_off_read,
        sound_gestalt_ptr,
        pitch_ranges_data_read,
        base_perm_read,
        perm_off_read,
        perms_data_read,
        chunks_data_read,
        base_chunk_read,
        chunk_off_read,
    };

    enum class Outcome : unsigned {
        unpinned_not_ready,
        pinned_not_ready,
        pinned_ready,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        frame.push_ebx_esi();
        const std::uint32_t channel = memory.load32(channel_arg_read, frame.channel_arg_addr());
        const std::uint32_t tag_datum = memory.load32(
            sound_tag_datum_read, at(channel, offsetof(SoundChannelLayout, sound_tag_datum)));

        const std::uint32_t tag_off = frame.compute_tag_offset(tag_datum);
        const std::uint32_t tag_def = memory.load32(sound_tag_def_read, tag_off + tags + 8u);

        const std::uint32_t base_pr = widen16(memory.load16(base_pitch_range_read, tag_def + 8u));
        const std::uint32_t pr_off = widen8(memory.load8(
            pitch_range_off_read, at(channel, offsetof(SoundChannelLayout, pitch_range_offset))));
        const std::uint32_t pr_idx = frame.add_eax(base_pr, pr_off);

        const std::uint32_t gestalt = memory.load32(sound_gestalt_ptr, sound_gestalt_global);
        frame.push_edi();
        const std::uint32_t pr_data = memory.load32(
            pitch_ranges_data_read, at(gestalt, offsetof(SoundGestaltLayout, pitch_ranges)));
        const std::uint32_t pr_w = frame.mul3_eax(pr_idx);
        const std::uint32_t base_perm = widen16(memory.load16(base_perm_read, pr_data + pr_w * 4u + 8u));
        const std::uint32_t perm_off = widen8(memory.load8(
            perm_off_read, at(channel, offsetof(SoundChannelLayout, permutation_offset))));
        const std::uint32_t perm_idx = frame.add_eax(base_perm, perm_off);

        const std::uint32_t perms_data = memory.load32(
            perms_data_read, at(gestalt, offsetof(SoundGestaltLayout, permutations)));
        const std::uint32_t chunks_data = memory.load32(
            chunks_data_read, at(gestalt, offsetof(SoundGestaltLayout, chunks)));
        const std::uint32_t perm_byte_off = frame.shl4_eax(perm_idx);
        const std::uint32_t base_chunk = widen16(memory.load16(base_chunk_read, perm_byte_off + perms_data + 0xcu));
        const std::uint32_t chunk_off = widen16(memory.load16(
            chunk_off_read, at(channel, offsetof(SoundChannelLayout, chunk_offset))));
        const std::uint32_t chunk_idx = frame.add_eax(base_chunk, chunk_off);
        const std::uint32_t chunk_w = frame.mul3_eax(chunk_idx);

        const std::uint32_t status = frame.call_ensure_ready(chunks_data + chunk_w * 4u, tag_datum);
        const bool should_pin = frame.test_should_pin(status);
        if (should_pin) {
            frame.call_pin_channel(channel);
        }
        const std::uint32_t ready = frame.finish(status);
        if (!should_pin) return Outcome::unpinned_not_ready;
        return ready ? Outcome::pinned_ready : Outcome::pinned_not_ready;
    }
};

} // namespace halo2::native_sound_channel_chunk_ready
