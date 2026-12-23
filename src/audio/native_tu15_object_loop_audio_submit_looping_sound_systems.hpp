#pragma once
// Native TU1.5 object loop audio looping sound submission (220C60).
#include <cstdint>

namespace halo2::native_object_loop_audio_submit_looping_sound {

namespace globals {
inline constexpr std::uint32_t kTrackNextNormalTable = 0x455ba8u;
inline constexpr std::uint32_t kTrackNextAltTable = 0x455bc4u;
inline constexpr std::uint32_t kTrackSoundOffTable = 0x455be0u;
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kZero = 0x46a0e8u;
inline constexpr std::uint32_t kEpsilon = 0x46a180u;
inline constexpr std::uint32_t kFadeRateScale = 0x46a1dcu;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kSoundChannelsArrayPtr = 0x4f2c4cu;
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
inline constexpr std::uint32_t kDefaultTrackMixPtr = 0x4f3cd8u;
inline constexpr std::uint32_t kLoopInstancesArrayPtr = 0x50ebe8u;
inline constexpr std::uint32_t kSoundMetadataPtr = 0x52d664u;
} // namespace globals

inline constexpr std::uint32_t kNormalizeVecTarget = 0x30bd0u;
inline constexpr std::uint32_t kCrossfadeChannelTarget = 0x129900u;
inline constexpr std::uint32_t kNearestListenerTarget = 0x12a810u;
inline constexpr std::uint32_t kSoundChannelLengthTarget = 0x12d320u;
inline constexpr std::uint32_t kSoundVectorToListenerTarget = 0x12d6f0u;
inline constexpr std::uint32_t kTransformDirTarget = 0x145200u;
inline constexpr std::uint32_t kDirToQuadWeightsTarget = 0x198cf0u;
inline constexpr std::uint32_t kDistanceAttenTarget = 0x198d80u;
inline constexpr std::uint32_t kQuantizePitchTarget = 0x21f960u;
inline constexpr std::uint32_t kCreateLoopInstanceTarget = 0x2218c0u;
inline constexpr std::uint32_t kReleaseLoopInstanceTarget = 0x221a80u;
inline constexpr std::uint32_t kFindPlayingTrackTarget = 0x222280u;
inline constexpr std::uint32_t kSpawnAltTrackTarget = 0x222320u;
inline constexpr std::uint32_t kStartTrackSoundTarget = 0x222350u;
inline constexpr std::uint32_t kFadeOutChannelTarget = 0x222710u;
inline constexpr std::uint32_t kFadeInChannelTarget = 0x222830u;
inline constexpr std::uint32_t kFindLoopInstanceTarget = 0x223990u;
inline constexpr std::uint32_t kUpdateLoopParamsTarget = 0x223a70u;

struct object_loop_audio_submit_looping_sound {
    enum class Outcome : unsigned {
        invalid_tag_or_disabled = 0u,
        create_failed = 1u,
        stopped_empty_released = 2u,
        track_started_new = 3u,
        track_alt_crossfaded = 4u,
        track_loop_transitioned = 5u,
        track_stop_faded_or_ended = 6u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.submit_looping_sound();
    }
};

} // namespace halo2::native_object_loop_audio_submit_looping_sound
