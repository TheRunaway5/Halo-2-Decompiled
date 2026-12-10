#pragma once
// Pure native logic for DirectSound voice format configuration (0x00386905).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_set_format {

inline constexpr std::uint32_t kUnpackWaveFormatTarget = 0x387b67u;
inline constexpr std::uint32_t kMaskToSpeakerBinTarget = 0x383e7du;
inline constexpr std::uint32_t kSetMixBinsTarget = 0x385d69u;
inline constexpr std::uint32_t kHzToPitchTarget = 0x38405au;
inline constexpr std::uint32_t kMaxAutoMixBins = 8u;

struct VoiceFormatSettings {
    std::uint8_t pad0[0x8];
    std::uint32_t flags;
    std::uint32_t unpacked_format_tag;
    std::uint32_t sample_rate_hz;
    std::uint32_t pad1;
    std::uint32_t pitch;
};
static_assert(offsetof(VoiceFormatSettings, flags) == 0x8u);
static_assert(offsetof(VoiceFormatSettings, unpacked_format_tag) == 0xcu);
static_assert(offsetof(VoiceFormatSettings, sample_rate_hz) == 0x10u);
static_assert(offsetof(VoiceFormatSettings, pitch) == 0x18u);

struct LocalMixBinPair {
    std::uint32_t bin_id;
    std::uint32_t volume;
};
static_assert(offsetof(LocalMixBinPair, bin_id) == 0x0u);
static_assert(offsetof(LocalMixBinPair, volume) == 0x4u);
static_assert(sizeof(LocalMixBinPair) == 0x8u);

namespace sound_frontend_dpc_set_format {

enum class Access : unsigned {
    arg_fmt_r,
    voice_flags_r,
    arg_apply_bins_r,
    local_count_init_w,
    local_entries_init_w,
    local_count_cond_r,
    pair_bin_w,
    local_count_vol_r,
    pair_vol_w,
    pair_bin_reload_r,
    local_count_inc_r,
    local_count_inc_w,
    sample_rate_r,
    pitch_w,
};

enum class Outcome : unsigned {
    kept_mix_bins,
    applied_channel_mask_bins,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t fmt_arg = memory.load32(Access::arg_fmt_r, ebp + 8u);
    const std::uint32_t voice = control.capture_voice_and_push_unpack(fmt_arg);
    const std::uint32_t mask_initial = control.call_unpack_format();
    Outcome outcome = Outcome::kept_mix_bins;

    if (!control.compare_zero(mask_initial)) {
        const std::uint32_t flags = memory.load32(Access::voice_flags_r, voice + std::uint32_t(offsetof(VoiceFormatSettings, flags)));
        if (control.test_mask32(flags, 0x200010u)) {
            const std::uint32_t apply_bins = memory.load32(Access::arg_apply_bins_r, ebp + 0xcu);
            if (!control.compare_zero(apply_bins)) {
                const std::uint32_t entries_base = control.init_entries_base(ebp);
                memory.store32(Access::local_count_init_w, ebp - 8u, 0u);
                memory.store32(Access::local_entries_init_w, ebp - 4u, entries_base);
                std::uint32_t mask = mask_initial;
                for (;;) {
                    const std::uint32_t idx = memory.load32(Access::local_count_cond_r, ebp - 8u);
                    if (!control.below_eight(idx)) break;
                    const std::uint32_t pair_addr = entries_base + idx * std::uint32_t(sizeof(LocalMixBinPair));
                    const std::uint32_t bin = control.call_mask_to_bin(mask, pair_addr);
                    memory.store32(Access::pair_bin_w, pair_addr + std::uint32_t(offsetof(LocalMixBinPair, bin_id)), bin);
                    const std::uint32_t idx2 = memory.load32(Access::local_count_vol_r, ebp - 8u);
                    memory.store32(Access::pair_vol_w, entries_base + idx2 * std::uint32_t(sizeof(LocalMixBinPair)) + std::uint32_t(offsetof(LocalMixBinPair, volume)), 0u);
                    const std::uint32_t bit = memory.load32(Access::pair_bin_reload_r, pair_addr);
                    mask = control.clear_mask_bit(mask, bit);
                    const std::uint32_t cur_cnt = memory.load32(Access::local_count_inc_r, ebp - 8u);
                    memory.store32(Access::local_count_inc_w, ebp - 8u, control.inc_count(cur_cnt));
                    if (control.compare_zero(mask)) break;
                }
                control.call_set_mix_bins(ebp - 8u, voice);
                outcome = Outcome::applied_channel_mask_bins;
            }
        }
    }
    const std::uint32_t sample_rate = memory.load32(Access::sample_rate_r, voice + std::uint32_t(offsetof(VoiceFormatSettings, sample_rate_hz)));
    const std::uint32_t pitch = control.call_hz_to_pitch_and_pop_edi(sample_rate);
    memory.store32(Access::pitch_w, voice + std::uint32_t(offsetof(VoiceFormatSettings, pitch)), pitch);
    control.finish();
    return outcome;
}

} // namespace sound_frontend_dpc_set_format
} // namespace halo2::native_sound_frontend_dpc_set_format
