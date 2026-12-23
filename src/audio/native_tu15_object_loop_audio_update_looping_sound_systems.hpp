#pragma once
// Native TU1.5 object loop audio per-loop update (18D5A0).
#include <cstdint>

namespace halo2::native_object_loop_audio_update_looping_sound {

namespace globals {
inline constexpr std::uint32_t kFadeDuration = 0x46a18cu;
inline constexpr std::uint32_t kObjectArrayPtr = 0x4ecbd0u;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kLoopingSoundsArrayPtr = 0x4f9b5cu;
inline constexpr std::uint32_t kEnvOverridePtr = 0x51df50u;
} // namespace globals

inline constexpr std::uint32_t kObjectOriginTarget = 0xbbe00u;
inline constexpr std::uint32_t kObjectForwardTarget = 0xbbff0u;
inline constexpr std::uint32_t kObjectVelocityTarget = 0xbc200u;
inline constexpr std::uint32_t kEvalObjectScaleTarget = 0xbcb70u;
inline constexpr std::uint32_t kFreeDatumTarget = 0x16e8a0u;
inline constexpr std::uint32_t kEncodeDirTarget = 0x18bbc0u;
inline constexpr std::uint32_t kBuildParamsTarget = 0x18f9b0u;
inline constexpr std::uint32_t kFindTaggedLoopTarget = 0x18ffb0u;
inline constexpr std::uint32_t kWithinRadiusTarget = 0x190460u;
inline constexpr std::uint32_t kListenerGainScaleTarget = 0x1904d0u;
inline constexpr std::uint32_t kStopLoopTarget = 0x220640u;
inline constexpr std::uint32_t kSubmitLoopTarget = 0x220c60u;

struct object_loop_audio_update_looping_sound {
    enum class Outcome : unsigned {
        already_stopped_kept = 0u,
        stopped_and_freed = 1u,
        out_of_listener_radius = 2u,
        submitted_active_finished = 3u,
        submitted_active_stop_dispatched = 4u,
        submitted_fadeout_fading = 5u,
        submitted_fadeout_completed = 6u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.update_looping_sound();
    }
};

} // namespace halo2::native_object_loop_audio_update_looping_sound
