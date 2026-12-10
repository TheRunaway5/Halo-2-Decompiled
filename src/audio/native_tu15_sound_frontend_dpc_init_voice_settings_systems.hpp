#pragma once
// Pure native logic for DirectSound voice settings initialization (0x00386EAA).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_init_voice_settings {

inline constexpr std::uint32_t kDefaultHeadroom = 0x258u;
inline constexpr std::uint32_t kAllocTagDsda = 0x61645344u;
inline constexpr std::uint32_t kAllocTrackedTarget = 0x387a32u;
inline constexpr std::uint32_t kSetFormatTarget = 0x386905u;
inline constexpr std::uint32_t kSetMixBinsTarget = 0x385d69u;
inline constexpr std::uint32_t kDefault3dParamsSrc1 = 0x38f934u;
inline constexpr std::uint32_t kDefault3dParamsSrc2 = 0x38f908u;

struct VoiceSettingsInit {
    std::uint8_t pad0[0x8];
    std::uint32_t flags;
    std::uint8_t pad1[0x10];
    std::uint32_t negated_headroom;
    std::uint32_t headroom;
    std::uint8_t pad2[0x90];
    std::uint32_t params_3d_ptr;
    std::uint32_t params_i3dl2_ptr;
};
static_assert(offsetof(VoiceSettingsInit, flags) == 0x8u);
static_assert(offsetof(VoiceSettingsInit, negated_headroom) == 0x1cu);
static_assert(offsetof(VoiceSettingsInit, headroom) == 0x20u);
static_assert(offsetof(VoiceSettingsInit, params_3d_ptr) == 0xb4u);
static_assert(offsetof(VoiceSettingsInit, params_i3dl2_ptr) == 0xb8u);

namespace sound_frontend_dpc_init_voice_settings {

enum class Access : unsigned {
    arg_flags_r,
    voice_flags_w,
    headroom_zero_w,
    headroom_default_w,
    params_3d_w,
    params_3d_reload1_r,
    params_3d_reload2_r,
    params_3d_dirty1_w,
    params_3d_reload3_r,
    params_3d_dirty2_w,
    flags_i3dl2_r,
    params_i3dl2_w,
    flags_hi_rmw_r,
    flags_hi_rmw_w,
    arg_mixbins_test_r,
    arg_fmt_push_r,
    arg_mixbins_push_r,
    headroom_r,
    neg_headroom_w,
};

enum class Outcome : unsigned {
    oom_3d_alloc,
    oom_i3dl2_alloc,
    initialized_auto_bins,
    initialized_explicit_bins,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t flags = memory.load32(Access::arg_flags_r, control.esp() + 4u);
    const std::uint32_t voice = control.prolog();
    const bool no_headroom1 = !control.test_mask32(flags, 0x182000u);
    memory.store32(Access::voice_flags_w, voice + std::uint32_t(offsetof(VoiceSettingsInit, flags)), flags);
    if (no_headroom1 || !control.test_mask32(flags, 0x200010u)) {
        memory.store32(Access::headroom_zero_w, voice + std::uint32_t(offsetof(VoiceSettingsInit, headroom)), 0u);
    } else {
        memory.store32(Access::headroom_default_w, voice + std::uint32_t(offsetof(VoiceSettingsInit, headroom)), kDefaultHeadroom);
    }

    if (!control.test_mask8(flags, 0x10u)) {
        const std::uint32_t p3d = control.alloc_block(0x386ed5u, 0x386ed7u, 0x386edcu, 0x386ee1u, 0x386ee6u, 0xa4u);
        const bool oom = control.ptr_to_hresult_ebp(p3d);
        memory.store32(Access::params_3d_w, voice + std::uint32_t(offsetof(VoiceSettingsInit, params_3d_ptr)), p3d);
        if (oom) {
            control.finish();
            return Outcome::oom_3d_alloc;
        }
        control.copy_3d_block1(p3d + 8u, kDefault3dParamsSrc1, 0x12u);
        const std::uint32_t p3d_1 = memory.load32(Access::params_3d_reload1_r, voice + std::uint32_t(offsetof(VoiceSettingsInit, params_3d_ptr)));
        control.copy_3d_block2(p3d_1, kDefault3dParamsSrc2, 9u);
        const std::uint32_t p3d_2 = memory.load32(Access::params_3d_reload2_r, voice + std::uint32_t(offsetof(VoiceSettingsInit, params_3d_ptr)));
        memory.store32(Access::params_3d_dirty1_w, p3d_2, 0x7ff0000u);
        const std::uint32_t p3d_3 = memory.load32(Access::params_3d_reload3_r, voice + std::uint32_t(offsetof(VoiceSettingsInit, params_3d_ptr)));
        control.pop_edi_before_dirty2();
        memory.store32(Access::params_3d_dirty2_w, p3d_3 + 0x7cu, 0x7f0000u);
        control.pop_esi_after_dirty2();
    }

    const std::uint32_t flags_now = memory.load32(Access::flags_i3dl2_r, voice + std::uint32_t(offsetof(VoiceSettingsInit, flags)));
    if (!control.test_mask32(flags_now, 0x400010u)) {
        const std::uint32_t pi3d = control.alloc_block(0x386f4du, 0x386f4fu, 0x386f51u, 0x386f56u, 0x386f5bu, 0x38u);
        memory.store32(Access::params_i3dl2_w, voice + std::uint32_t(offsetof(VoiceSettingsInit, params_i3dl2_ptr)), pi3d);
        const std::uint32_t hr = control.ptr_to_hresult_eax(pi3d);
        const std::uint32_t hi = memory.load8(Access::flags_hi_rmw_r, voice + 0xbu);
        memory.store8(Access::flags_hi_rmw_w, voice + 0xbu, control.or8_bit1(hi));
        control.set_ebp(hr);
    }

    if (control.hresult_failed()) {
        control.finish();
        return Outcome::oom_i3dl2_alloc;
    }

    control.clear_eax();
    const std::uint32_t mixbins_arg = memory.load32(Access::arg_mixbins_test_r, control.esp() + 0x14u);
    control.push_auto_bins_flag(voice, mixbins_arg);
    const std::uint32_t fmt_arg = memory.load32(Access::arg_fmt_push_r, control.esp() + 0x14u);
    const std::uint32_t applied = control.call_set_format(fmt_arg);
    Outcome outcome = Outcome::initialized_auto_bins;
    if (control.test_zero32(applied)) {
        const std::uint32_t mb_arg = memory.load32(Access::arg_mixbins_push_r, control.esp() + 0x14u);
        control.call_set_mix_bins(voice, mb_arg);
        outcome = Outcome::initialized_explicit_bins;
    }
    const std::uint32_t headroom = memory.load32(Access::headroom_r, voice + std::uint32_t(offsetof(VoiceSettingsInit, headroom)));
    memory.store32(Access::neg_headroom_w, voice + std::uint32_t(offsetof(VoiceSettingsInit, negated_headroom)), control.negate32(headroom));
    control.finish();
    return outcome;
}

} // namespace sound_frontend_dpc_init_voice_settings
} // namespace halo2::native_sound_frontend_dpc_init_voice_settings
