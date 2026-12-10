#pragma once
// Pure native logic for DirectSound buffer descriptor voice setup (0x00386FD1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_init_buffer_settings {

inline constexpr std::uint32_t kDefaultSubmixFormatAddr = 0x38f828u;
inline constexpr std::uint32_t kInitVoiceSettingsTarget = 0x386eaau;
inline constexpr std::uint32_t kSetBufferDataTarget = 0x38698bu;

struct BufferDescriptor {
    std::uint32_t size;
    std::uint32_t flags;
    std::uint32_t buffer_bytes;
    std::uint32_t wave_format_ptr;
    std::uint32_t mix_bins_ptr;
    std::uint32_t input_mix_bin;
};
static_assert(offsetof(BufferDescriptor, flags) == 0x4u);
static_assert(offsetof(BufferDescriptor, buffer_bytes) == 0x8u);
static_assert(offsetof(BufferDescriptor, wave_format_ptr) == 0xcu);
static_assert(offsetof(BufferDescriptor, mix_bins_ptr) == 0x10u);
static_assert(offsetof(BufferDescriptor, input_mix_bin) == 0x14u);

struct VoiceBufferSettings {
    std::uint8_t pad0[0xd4];
    std::uint32_t submix_input_bin;
};
static_assert(offsetof(VoiceBufferSettings, submix_input_bin) == 0xd4u);

namespace sound_frontend_dpc_init_buffer_settings {

enum class Access : unsigned {
    arg_desc_r,
    desc_flags_r,
    desc_fmt_r,
    desc_mixbins_r,
    desc_flags_post_r,
    desc_input_bin_r,
    voice_input_bin_w,
    voice_default_bin_w,
    desc_bytes_r,
};

enum class Outcome : unsigned {
    init_failed,
    initialized_no_buffer,
    initialized_with_buffer,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_esi();
    const std::uint32_t desc = memory.load32(Access::arg_desc_r, control.esp() + 8u);
    const std::uint32_t flags = memory.load32(Access::desc_flags_r, desc + std::uint32_t(offsetof(BufferDescriptor, flags)));
    const bool use_desc_fmt = control.test_submix_and_save_edi(flags);
    std::uint32_t fmt = kDefaultSubmixFormatAddr;
    if (use_desc_fmt) {
        fmt = memory.load32(Access::desc_fmt_r, desc + std::uint32_t(offsetof(BufferDescriptor, wave_format_ptr)));
    }
    const std::uint32_t mixbins = memory.load32(Access::desc_mixbins_r, desc + std::uint32_t(offsetof(BufferDescriptor, mix_bins_ptr)));
    const std::uint32_t voice = control.voice_ptr();
    const std::uint32_t hr = control.call_init_voice(mixbins, fmt, flags, voice);
    if (control.hresult_failed(hr)) {
        control.finish();
        return Outcome::init_failed;
    }
    const std::uint32_t flags2 = memory.load32(Access::desc_flags_post_r, desc + std::uint32_t(offsetof(BufferDescriptor, flags)));
    if (!control.test_mask32(flags2, 0x180000u)) {
        const std::uint32_t input_bin = memory.load32(Access::desc_input_bin_r, desc + std::uint32_t(offsetof(BufferDescriptor, input_mix_bin)));
        memory.store32(Access::voice_input_bin_w, voice + std::uint32_t(offsetof(VoiceBufferSettings, submix_input_bin)), input_bin);
    } else if (!control.test_high_byte_mask(flags2, 0x20u)) {
        memory.store32(Access::voice_default_bin_w, voice + std::uint32_t(offsetof(VoiceBufferSettings, submix_input_bin)), 0x1fu);
    }
    const std::uint32_t buffer_bytes = memory.load32(Access::desc_bytes_r, desc + std::uint32_t(offsetof(BufferDescriptor, buffer_bytes)));
    if (control.test_zero32(buffer_bytes)) {
        control.finish();
        return Outcome::initialized_no_buffer;
    }
    control.call_set_buffer_data(buffer_bytes, voice);
    control.finish();
    return Outcome::initialized_with_buffer;
}

} // namespace sound_frontend_dpc_init_buffer_settings
} // namespace halo2::native_sound_frontend_dpc_init_buffer_settings
