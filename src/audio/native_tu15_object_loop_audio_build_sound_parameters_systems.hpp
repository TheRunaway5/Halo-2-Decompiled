#pragma once
// Native TU1.5 object loop audio sound parameter builder (18F9B0).
#include <cstdint>

namespace halo2::native_object_loop_audio_build_sound_parameters {

namespace globals {
inline constexpr std::uint32_t kDefaultGainPtr = 0x44ebd8u;
inline constexpr std::uint32_t kDefaultPosPtr = 0x474ce8u;
inline constexpr std::uint32_t kDefaultDirPtr = 0x474d10u;
inline constexpr std::uint32_t kObjectArrayPtr = 0x4ecbd0u;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kProjectileArrayPtr = 0x4f720cu;
inline constexpr std::uint32_t kLoopingSoundsArrayPtr = 0x4f9b5cu;
inline constexpr std::uint32_t kParticleEmitterArrayPtr = 0x52d68cu;
} // namespace globals

inline constexpr std::uint32_t kLookupMarkerTarget = 0xbac70u;
inline constexpr std::uint32_t kObjectMarkerTransformTarget = 0xbad60u;
inline constexpr std::uint32_t kObjectVelocityTarget = 0xbc200u;
inline constexpr std::uint32_t kObjectClusterTarget = 0xbc330u;
inline constexpr std::uint32_t kEvalObjectScaleTarget = 0xbcb70u;
inline constexpr std::uint32_t kPointLocationTarget = 0x11e600u;
inline constexpr std::uint32_t kEvalProjectileSoundTarget = 0x17e160u;
inline constexpr std::uint32_t kQuantizeGainTarget = 0x18b580u;
inline constexpr std::uint32_t kEncodeDirTarget = 0x18bbc0u;
inline constexpr std::uint32_t kObjectPlaybackFlagsTarget = 0x1902e0u;
inline constexpr std::uint32_t kParticleSoundParamsTarget = 0x230b10u;

struct object_loop_audio_build_sound_parameters {
    enum class Outcome : unsigned {
        type3_projectile_active = 0u,
        type3_projectile_fallback = 1u,
        type2_particle_active = 2u,
        type2_particle_fallback = 3u,
        type0_ambient_non_object = 4u,
        type1_object_with_overrides = 5u,
        type1_object_direct = 6u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.build_parameters();
    }
};

} // namespace halo2::native_object_loop_audio_build_sound_parameters
