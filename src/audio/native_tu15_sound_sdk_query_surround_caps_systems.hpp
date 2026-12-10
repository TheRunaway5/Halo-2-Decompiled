#pragma once
// Pure native logic for Xbox audio surround/NV speaker capability query (0x0037DA9A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_query_surround_caps {

inline constexpr std::uint32_t kQueryNvSettingTarget = 0x2e101cu;
inline constexpr std::uint32_t kGetSpeakerConfigTarget = 0x33c29du;
inline constexpr std::uint32_t kNvAudioSettingIndex = 9u;

struct QueryCapsFrame {
    std::uint32_t value_type;
    std::uint32_t audio_flags;
    std::uint32_t saved_ebp;
};
static_assert(offsetof(QueryCapsFrame, value_type) == 0x0u);
static_assert(offsetof(QueryCapsFrame, audio_flags) == 0x4u);
static_assert(offsetof(QueryCapsFrame, saved_ebp) == 0x8u);

namespace sound_sdk_query_surround_caps {

enum class Access : unsigned {
    flags_zero_rmw_r,
    flags_zero_rmw_w,
    flags_hi_clear_rmw_r,
    flags_hi_clear_rmw_w,
    flags_mono_w,
    flags_ret_r,
};

enum class Outcome : unsigned {
    forced_mono_config,
    cleared_high_caps,
    kept_nv_caps,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_and_query_nv();
    if (control.query_failed()) {
        const std::uint32_t cur = memory.load32(Access::flags_zero_rmw_r, ebp - 4u);
        memory.store32(Access::flags_zero_rmw_w, ebp - 4u, control.clear32(cur));
    }
    const std::uint32_t spk = control.call_required_speaker_config();
    Outcome outcome = Outcome::kept_nv_caps;
    if (control.equals32(spk, 3u)) {
        memory.store32(Access::flags_mono_w, ebp - 4u, 1u);
        outcome = Outcome::forced_mono_config;
    } else if (control.equals32(spk, 6u)) {
        const std::uint32_t hi = memory.load16(Access::flags_hi_clear_rmw_r, ebp - 2u);
        memory.store16(Access::flags_hi_clear_rmw_w, ebp - 2u, control.clear16(hi));
        outcome = Outcome::cleared_high_caps;
    }
    (void)memory.load32(Access::flags_ret_r, ebp - 4u);
    control.finish();
    return outcome;
}

} // namespace sound_sdk_query_surround_caps
} // namespace halo2::native_sound_sdk_query_surround_caps
