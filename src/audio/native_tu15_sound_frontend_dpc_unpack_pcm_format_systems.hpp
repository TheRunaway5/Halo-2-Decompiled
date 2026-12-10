#pragma once
// Pure native logic for DirectSound PCM WAVEFORMATEX unpacking (0x00387ACE).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_unpack_pcm_format {

struct PackedWaveFormat {
    std::uint16_t format_tag;
    std::uint8_t channels;
    std::uint8_t bits_per_sample;
    std::uint32_t sample_rate;
    std::uint32_t block_align;
};
static_assert(offsetof(PackedWaveFormat, format_tag) == 0x0u);
static_assert(offsetof(PackedWaveFormat, channels) == 0x2u);
static_assert(offsetof(PackedWaveFormat, bits_per_sample) == 0x3u);
static_assert(offsetof(PackedWaveFormat, sample_rate) == 0x4u);
static_assert(offsetof(PackedWaveFormat, block_align) == 0x8u);

struct WaveFormatEx {
    std::uint16_t format_tag;
    std::uint16_t channels;
    std::uint32_t sample_rate;
    std::uint32_t avg_bytes_per_sec;
    std::uint16_t block_align;
    std::uint16_t bits_per_sample;
};
static_assert(offsetof(WaveFormatEx, channels) == 0x2u);
static_assert(offsetof(WaveFormatEx, sample_rate) == 0x4u);
static_assert(offsetof(WaveFormatEx, block_align) == 0xcu);
static_assert(offsetof(WaveFormatEx, bits_per_sample) == 0xeu);

namespace sound_frontend_dpc_unpack_pcm_format {

enum class Access : unsigned {
    arg_dst_r,
    arg_src_r,
    dst_tag_w,
    src_channels_r,
    dst_channels_w,
    src_bits_r,
    dst_bits_w,
    src_rate_r,
    dst_rate_w,
    src_align_r,
    dst_align_w,
};

enum class Outcome : unsigned {
    unpacked,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t dst = memory.load32(Access::arg_dst_r, control.esp() + 4u);
    const std::uint32_t src = memory.load32(Access::arg_src_r, control.esp() + 8u);
    memory.store16(Access::dst_tag_w, dst + std::uint32_t(offsetof(PackedWaveFormat, format_tag)), 1u);
    const std::uint32_t channels = memory.load8(Access::src_channels_r, src + std::uint32_t(offsetof(WaveFormatEx, channels)));
    memory.store8(Access::dst_channels_w, dst + std::uint32_t(offsetof(PackedWaveFormat, channels)), channels);
    const std::uint32_t bits = memory.load8(Access::src_bits_r, src + std::uint32_t(offsetof(WaveFormatEx, bits_per_sample)));
    memory.store8(Access::dst_bits_w, dst + std::uint32_t(offsetof(PackedWaveFormat, bits_per_sample)), bits);
    const std::uint32_t rate = memory.load32(Access::src_rate_r, src + std::uint32_t(offsetof(WaveFormatEx, sample_rate)));
    memory.store32(Access::dst_rate_w, dst + std::uint32_t(offsetof(PackedWaveFormat, sample_rate)), rate);
    const std::uint32_t align = memory.load8(Access::src_align_r, src + std::uint32_t(offsetof(WaveFormatEx, block_align)));
    memory.store32(Access::dst_align_w, dst + std::uint32_t(offsetof(PackedWaveFormat, block_align)), align);
    control.finish();
    return Outcome::unpacked;
}

} // namespace sound_frontend_dpc_unpack_pcm_format
} // namespace halo2::native_sound_frontend_dpc_unpack_pcm_format
