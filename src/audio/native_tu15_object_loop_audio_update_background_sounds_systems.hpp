#pragma once
// Native TU1.5 object loop audio background sound updater (18DC70).
#include <cstdint>

namespace halo2::native_object_loop_audio_update_background_sounds {

namespace globals {
inline constexpr std::uint32_t kMinDb = 0x455b0cu;
inline constexpr std::uint32_t kLn10 = 0x455b14u;
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kThree = 0x46a0e4u;
inline constexpr std::uint32_t kSmallEps = 0x46a0ecu;
inline constexpr std::uint32_t kTwenty = 0x46a118u;
inline constexpr std::uint32_t kTwo = 0x46a11cu;
inline constexpr std::uint32_t kInvTwenty = 0x46a12cu;
inline constexpr std::uint32_t kUnderwaterScale = 0x47365cu;
inline constexpr std::uint32_t kDefaultListenerIndex = 0x474c24u;
inline constexpr std::uint32_t kBspStatePtr = 0x4ecc18u;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kEnvHistoryPtr = 0x4f9b58u;
inline constexpr std::uint32_t kLoopingSoundsArrayPtr = 0x4f9b5cu;
inline constexpr std::uint32_t kUnderwaterFlagPtr = 0x515f00u;
inline constexpr std::uint32_t kEnvOverridePtr = 0x51df50u;
} // namespace globals

inline constexpr std::uint32_t kPortalDistanceTarget = 0x14dd70u;
inline constexpr std::uint32_t kAllocDatumTarget = 0x16e6a0u;
inline constexpr std::uint32_t kFindBackgroundClustersTarget = 0x190520u;

struct object_loop_audio_update_background_sounds {
    enum class Outcome : unsigned {
        invalid_cluster_no_sounds = 0u,
        override_env_added_and_allocated = 1u,
        existing_loop_blended_and_decayed = 2u,
        stale_loop_marked_stopped = 3u,
        background_transition_portal_used = 4u,
        cluster_ambient_allocated = 5u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.update_background_sounds();
    }
};

} // namespace halo2::native_object_loop_audio_update_background_sounds
