#pragma once
// Native TU1.5 object loop audio frame update (18EE50).
#include <cstdint>

namespace halo2::native_object_loop_audio_update_frame {

namespace globals {
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
inline constexpr std::uint32_t kEnvOverridePtr = 0x51df50u;
inline constexpr std::uint32_t kTimeStatePtr = 0x4f9b58u;
inline constexpr std::uint32_t kGameTimePtr = 0x51df54u;
inline constexpr std::uint32_t kLoopingSoundsArrayPtr = 0x4f9b5cu;
inline constexpr std::uint32_t kAudibleClusterBits = 0x55d730u;
} // namespace globals

inline constexpr std::uint32_t kDatumSizeOff = 0x24u;
inline constexpr std::uint32_t kMaxIndexOff = 0x38u;
inline constexpr std::uint32_t kDataPtrOff = 0x44u;
inline constexpr std::uint32_t kBitmapPtrOff = 0x48u;

inline constexpr std::uint32_t kResetEnvTarget = 0x129f10u;
inline constexpr std::uint32_t kMarkClustersTarget = 0x18f900u;
inline constexpr std::uint32_t kUpdateListenersTarget = 0x18e970u;
inline constexpr std::uint32_t kUpdateEffectsTarget = 0x22c560u;
inline constexpr std::uint32_t kTickImpulsesTarget = 0x18ed80u;
inline constexpr std::uint32_t kSetEnvTarget = 0x129dd0u;
inline constexpr std::uint32_t kGcEffectsTarget = 0x223da0u;
inline constexpr std::uint32_t kUpdateLoopTarget = 0x18d5a0u;
inline constexpr std::uint32_t kLookupObjectTarget = 0xbcdf0u;
inline constexpr std::uint32_t kFindTaggedLoopTarget = 0x18ffb0u;
inline constexpr std::uint32_t kFreeDatumTarget = 0x16e8a0u;
inline constexpr std::uint32_t kObjectExistsTarget = 0xbbd50u;
inline constexpr std::uint32_t kObjectClusterTarget = 0xbc330u;

struct object_loop_audio_update_frame {
    enum class Outcome : unsigned {
        no_loops_env_default = 0u,
        env_reset_triggered = 1u,
        non_object_loop_updated = 2u,
        type4_expired_flagged = 3u,
        missing_object_freed_plain = 4u,
        missing_object_freed_unlinked = 5u,
        object_loop_audible_updated = 6u,
        object_loop_inaudible_muted = 7u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.update_frame();
    }
};

} // namespace halo2::native_object_loop_audio_update_frame
