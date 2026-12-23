#pragma once
// Native TU1.5 object loop audio sound-effects update (22C560).
#include <cstdint>

namespace halo2::native_object_loop_audio_update_sound_effects {

namespace globals {
inline constexpr std::uint32_t kEpsilon = 0x46a180u;
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kEffectParamsTablePtr = 0x474ce8u;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kSoundEffectsArrayPtr = 0x52d670u;
inline constexpr std::uint32_t kActiveEffectSlotsPtr = 0x52d684u;
} // namespace globals

inline constexpr std::uint32_t kEvaluateCurveTarget = 0x13de70u;
inline constexpr std::uint32_t kResolveEffectDspTarget = 0x18fe80u;
inline constexpr std::uint32_t kLookupEffectTemplateTarget = 0x1903a0u;
inline constexpr std::uint32_t kStopEffectTarget = 0x224040u;
inline constexpr std::uint32_t kCommitDspBlocksTarget = 0x226370u;
inline constexpr std::uint32_t kBuildDspPacketTarget = 0x2292e0u;

struct object_loop_audio_update_sound_effects {
    enum class Outcome : unsigned {
        both_slots_inactive = 0u,
        slot0_zero_curve = 1u,
        slot0_interpolated_active = 2u,
        slot0_raw_expired_stopped = 3u,
        slot1_active_no_dsp = 4u,
        slot1_active_dsp_copied = 5u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.update_sound_effects();
    }
};

} // namespace halo2::native_object_loop_audio_update_sound_effects
