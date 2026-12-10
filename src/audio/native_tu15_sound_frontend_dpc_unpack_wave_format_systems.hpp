#pragma once
// Pure native logic for DirectSound WAVEFORMATEX tag dispatcher (0x00387B67).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_unpack_wave_format {

inline constexpr std::uint32_t kUnpackPcmTarget = 0x387aceu;
inline constexpr std::uint32_t kUnpackAdpcmTarget = 0x387af7u;
inline constexpr std::uint32_t kUnpackExtensibleTarget = 0x387b1eu;

struct WaveFormatHeader {
    std::uint16_t format_tag;
};
static_assert(offsetof(WaveFormatHeader, format_tag) == 0x0u);

namespace sound_frontend_dpc_unpack_wave_format {

enum class Access : unsigned {
    arg_src_r,
    format_tag_r,
    dst_pcm_r,
    dst_adpcm_r,
    dst_ext_r,
};

enum class Outcome : unsigned {
    pcm_format,
    adpcm_format,
    extensible_format,
    unsupported_format,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t src = memory.load32(Access::arg_src_r, control.esp() + 8u);
    const std::uint32_t tag = memory.load16(Access::format_tag_r, src + std::uint32_t(offsetof(WaveFormatHeader, format_tag)));
    control.prolog();
    if (control.dec_is_pcm(tag)) {
        control.push_src(0x387b9au, src);
        const std::uint32_t dst = memory.load32(Access::dst_pcm_r, control.esp() + 0xcu);
        control.call_pcm(dst);
        control.finish();
        return Outcome::pcm_format;
    }
    if (control.sub_is_adpcm()) {
        control.push_src(0x387b8eu, src);
        const std::uint32_t dst = memory.load32(Access::dst_adpcm_r, control.esp() + 0xcu);
        control.call_adpcm(dst);
        control.finish();
        return Outcome::adpcm_format;
    }
    if (control.sub_is_extensible()) {
        control.push_src(0x387b80u, src);
        const std::uint32_t dst = memory.load32(Access::dst_ext_r, control.esp() + 0xcu);
        control.call_extensible(dst);
        control.finish();
        return Outcome::extensible_format;
    }
    control.finish();
    return Outcome::unsupported_format;
}

} // namespace sound_frontend_dpc_unpack_wave_format
} // namespace halo2::native_sound_frontend_dpc_unpack_wave_format
