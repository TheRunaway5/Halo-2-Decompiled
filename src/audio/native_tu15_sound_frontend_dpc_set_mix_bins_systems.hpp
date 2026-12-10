#pragma once
// Pure native logic for DirectSound voice mix-bin assignment (0x00385D69).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_set_mix_bins {

inline constexpr std::uint32_t kDefault3dMixBinsAddr = 0x38f97cu;
inline constexpr std::uint32_t kDefaultSubmixMixBinsAddr = 0x38f85cu;
inline constexpr std::uint32_t kDefaultChannelMixBinsTableAddr = 0x38f84cu;
inline constexpr std::uint32_t kApplySubmixHeadroomTarget = 0x3845e0u;

struct MixBinsDescriptor {
    std::uint32_t count;
    std::uint32_t entries_ptr;
};
static_assert(offsetof(MixBinsDescriptor, count) == 0x0u);
static_assert(offsetof(MixBinsDescriptor, entries_ptr) == 0x4u);

struct MixBinVolumePair {
    std::uint32_t mix_bin;
    std::uint32_t volume;
};
static_assert(offsetof(MixBinVolumePair, mix_bin) == 0x0u);
static_assert(offsetof(MixBinVolumePair, volume) == 0x4u);
static_assert(sizeof(MixBinVolumePair) == 0x8u);

struct VoiceSettings {
    std::uint8_t pad0[0x8];
    std::uint32_t flags;
    std::uint8_t pad1[0x2];
    std::uint8_t channel_count;
    std::uint8_t pad2[0x15];
    std::uint32_t mix_bin_count;
    std::uint8_t mix_bin_ids[0x8];
    std::uint32_t mix_bin_volumes[0x20];
    std::uint32_t output_submix_ptr;
    std::uint32_t voice_3d_params_ptr;
};
static_assert(offsetof(VoiceSettings, flags) == 0x8u);
static_assert(offsetof(VoiceSettings, channel_count) == 0xeu);
static_assert(offsetof(VoiceSettings, mix_bin_count) == 0x24u);
static_assert(offsetof(VoiceSettings, mix_bin_ids) == 0x28u);
static_assert(offsetof(VoiceSettings, mix_bin_volumes) == 0x30u);
static_assert(offsetof(VoiceSettings, output_submix_ptr) == 0xb0u);
static_assert(offsetof(VoiceSettings, voice_3d_params_ptr) == 0xb4u);

struct Voice3dParams {
    std::uint8_t pad0[0x3];
    std::uint8_t dirty_flags;
    std::uint8_t pad1[0x54];
    std::uint32_t mode_flags;
};
static_assert(offsetof(Voice3dParams, dirty_flags) == 0x3u);
static_assert(offsetof(Voice3dParams, mode_flags) == 0x58u);

namespace sound_frontend_dpc_set_mix_bins {

enum class Access : unsigned {
    arg_bins_r,
    flags_default_r,
    submix_default_r,
    channels_default_r,
    channel_table_r,
    bin_count_check_r,
    entries_id_ptr_r,
    entry_bin_id_r,
    voice_bin_id_w,
    entries_vol_ptr_r,
    entry_volume_r,
    voice_bin_vol_w,
    bin_count_loop_r,
    bin_count_final_r,
    voice_bin_count_w,
    submix_ptr_r,
    submix_settings_r,
    submix_flags_r,
    submix_headroom_r,
    voice_3d_flag_r,
    voice_3d_count_r,
    voice_lfe_bin_r,
    p3d_set_ptr_r,
    p3d_set_test_r,
    p3d_set_flags_rmw_r,
    p3d_set_flags_rmw_w,
    p3d_set_ptr2_r,
    p3d_set_dirty_rmw_r,
    p3d_set_dirty_rmw_w,
    p3d_clr_ptr_r,
    p3d_clr_test_r,
    p3d_clr_flags_rmw_r,
    p3d_clr_flags_rmw_w,
    p3d_clr_ptr2_r,
    p3d_clr_dirty_rmw_r,
    p3d_clr_dirty_rmw_w,
};

enum class Outcome : unsigned {
    explicit_bins,
    default_3d_bins,
    default_submix_bins,
    default_channel_bins,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    std::uint32_t desc = memory.load32(Access::arg_bins_r, control.esp() + 4u);
    const std::uint32_t voice = control.prolog();
    Outcome outcome = Outcome::explicit_bins;
    if (control.compare_zero(desc)) {
        const std::uint32_t flags = memory.load32(Access::flags_default_r, voice + std::uint32_t(offsetof(VoiceSettings, flags)));
        if (!control.test_mask32(flags, 0x200010u)) {
            desc = control.select_default_desc(kDefault3dMixBinsAddr);
            outcome = Outcome::default_3d_bins;
        } else {
            const std::uint32_t submix = memory.load32(Access::submix_default_r, voice + std::uint32_t(offsetof(VoiceSettings, output_submix_ptr)));
            if (!control.compare_zero(submix)) {
                desc = control.select_default_desc(kDefaultSubmixMixBinsAddr);
                outcome = Outcome::default_submix_bins;
            } else {
                const std::uint32_t channels = memory.load8(Access::channels_default_r, voice + std::uint32_t(offsetof(VoiceSettings, channel_count)));
                const std::uint32_t idx = control.shift_right1(channels);
                desc = memory.load32(Access::channel_table_r, kDefaultChannelMixBinsTableAddr + idx * 4u);
                outcome = Outcome::default_channel_bins;
            }
        }
    }
    const std::uint32_t initial_count = memory.load32(Access::bin_count_check_r, desc + std::uint32_t(offsetof(MixBinsDescriptor, count)));
    if (control.has_bins(initial_count)) {
        control.push_edi();
        std::uint32_t i = 0u;
        for (;;) {
            const std::uint32_t entries1 = memory.load32(Access::entries_id_ptr_r, desc + std::uint32_t(offsetof(MixBinsDescriptor, entries_ptr)));
            const std::uint32_t bin_id = memory.load8(Access::entry_bin_id_r, entries1 + i * std::uint32_t(sizeof(MixBinVolumePair)));
            memory.store8(Access::voice_bin_id_w, voice + std::uint32_t(offsetof(VoiceSettings, mix_bin_ids)) + i, bin_id);
            const std::uint32_t entries2 = memory.load32(Access::entries_vol_ptr_r, desc + std::uint32_t(offsetof(MixBinsDescriptor, entries_ptr)));
            const std::uint32_t vol = memory.load32(Access::entry_volume_r, entries2 + i * std::uint32_t(sizeof(MixBinVolumePair)) + std::uint32_t(offsetof(MixBinVolumePair, volume)));
            i = control.zero_ext_bin_and_inc(bin_id);
            memory.store32(Access::voice_bin_vol_w, voice + std::uint32_t(offsetof(VoiceSettings, mix_bin_volumes)) + (bin_id & 0xffu) * 4u, vol);
            const std::uint32_t limit = memory.load32(Access::bin_count_loop_r, desc + std::uint32_t(offsetof(MixBinsDescriptor, count)));
            if (!control.below_limit(i, limit)) break;
        }
        control.pop_edi();
    }
    const std::uint32_t final_count = memory.load32(Access::bin_count_final_r, desc + std::uint32_t(offsetof(MixBinsDescriptor, count)));
    memory.store32(Access::voice_bin_count_w, voice + std::uint32_t(offsetof(VoiceSettings, mix_bin_count)), final_count);

    const std::uint32_t submix = memory.load32(Access::submix_ptr_r, voice + std::uint32_t(offsetof(VoiceSettings, output_submix_ptr)));
    if (!control.test_zero32(submix)) {
        const std::uint32_t sub_settings = memory.load32(Access::submix_settings_r, submix + 0x1cu);
        const std::uint32_t sub_flags = memory.load32(Access::submix_flags_r, sub_settings + 0x8u);
        if (!control.test_mask32(sub_flags, 0x82000u)) {
            const std::uint32_t headroom = memory.load32(Access::submix_headroom_r, sub_settings + 0xd4u);
            control.call_apply_headroom(voice, headroom);
        }
    }

    const std::uint32_t voice_flags_lo = memory.load8(Access::voice_3d_flag_r, voice + std::uint32_t(offsetof(VoiceSettings, flags)));
    if (!control.test_mask8(voice_flags_lo, 0x10u)) {
        const std::uint32_t count = memory.load32(Access::voice_3d_count_r, voice + std::uint32_t(offsetof(VoiceSettings, mix_bin_count)));
        const bool has_five = control.compare_five_and_load_bit2(count);
        const std::uint32_t p3d_slot = voice + std::uint32_t(offsetof(VoiceSettings, voice_3d_params_ptr));
        bool enable_center = false;
        if (has_five) {
            const std::uint32_t bin4 = memory.load8(Access::voice_lfe_bin_r, voice + 0x2cu);
            enable_center = control.equals_byte2(bin4);
        }
        if (enable_center) {
            control.set_p3d_slot_ecx(p3d_slot);
            const std::uint32_t p3d = memory.load32(Access::p3d_set_ptr_r, p3d_slot);
            const std::uint32_t mode_lo = memory.load8(Access::p3d_set_test_r, p3d + std::uint32_t(offsetof(Voice3dParams, mode_flags)));
            if (control.test_mask8(mode_lo, 2u)) {
                const std::uint32_t mode = memory.load32(Access::p3d_set_flags_rmw_r, p3d + std::uint32_t(offsetof(Voice3dParams, mode_flags)));
                memory.store32(Access::p3d_set_flags_rmw_w, p3d + std::uint32_t(offsetof(Voice3dParams, mode_flags)), control.or32_bit2(mode));
                const std::uint32_t p3d2 = memory.load32(Access::p3d_set_ptr2_r, p3d_slot);
                const std::uint32_t dirty = memory.load8(Access::p3d_set_dirty_rmw_r, p3d2 + std::uint32_t(offsetof(Voice3dParams, dirty_flags)));
                memory.store8(Access::p3d_set_dirty_rmw_w, p3d2 + std::uint32_t(offsetof(Voice3dParams, dirty_flags)), control.or8_bit4(dirty));
            }
        } else {
            control.set_p3d_slot_ecx(p3d_slot);
            const std::uint32_t p3d = memory.load32(Access::p3d_clr_ptr_r, p3d_slot);
            const std::uint32_t mode_lo = memory.load8(Access::p3d_clr_test_r, p3d + std::uint32_t(offsetof(Voice3dParams, mode_flags)));
            if (!control.test_mask8(mode_lo, 2u)) {
                const std::uint32_t mode = memory.load32(Access::p3d_clr_flags_rmw_r, p3d + std::uint32_t(offsetof(Voice3dParams, mode_flags)));
                memory.store32(Access::p3d_clr_flags_rmw_w, p3d + std::uint32_t(offsetof(Voice3dParams, mode_flags)), control.and32_not_bit2(mode));
                const std::uint32_t p3d2 = memory.load32(Access::p3d_clr_ptr2_r, p3d_slot);
                const std::uint32_t dirty = memory.load8(Access::p3d_clr_dirty_rmw_r, p3d2 + std::uint32_t(offsetof(Voice3dParams, dirty_flags)));
                memory.store8(Access::p3d_clr_dirty_rmw_w, p3d2 + std::uint32_t(offsetof(Voice3dParams, dirty_flags)), control.or8_bit4(dirty));
            }
        }
    }
    control.finish();
    return outcome;
}

} // namespace sound_frontend_dpc_set_mix_bins
} // namespace halo2::native_sound_frontend_dpc_set_mix_bins
