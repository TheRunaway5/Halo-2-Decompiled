#pragma once
// Native TU1.5 object loop audio listener reverb & environment update (18E970).
#include <cstdint>

namespace halo2::native_object_loop_audio_update_listener_reverb {

namespace globals {
inline constexpr std::uint32_t kTwoPi = 0x44923cu;
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kSmallEps = 0x46a0ecu;
inline constexpr std::uint32_t kDefaultBlend = 0x46a11cu;
inline constexpr std::uint32_t kBspStatePtr = 0x4ecc18u;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
inline constexpr std::uint32_t kUserMappingPtr = 0x4f54f0u;
inline constexpr std::uint32_t kEnvHistoryPtr = 0x4f9b58u;
} // namespace globals

inline constexpr std::uint32_t kBlendReverbTarget = 0x129170u;
inline constexpr std::uint32_t kPlayTransitionTarget = 0x18cdd0u;
inline constexpr std::uint32_t kProjectPortalTarget = 0x18d960u;
inline constexpr std::uint32_t kUpdateBackgroundTarget = 0x18dc70u;
inline constexpr std::uint32_t kFindReverbClustersTarget = 0x190a80u;

struct object_loop_audio_update_listener_reverb {
    enum class Outcome : unsigned {
        no_active_users = 0u,
        listener_inactive_or_unclustered = 1u,
        reverb_with_projected_portal = 2u,
        reverb_with_fallback_slot = 3u,
        environment_transition_played = 4u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.update_listener_reverb();
    }
};

} // namespace halo2::native_object_loop_audio_update_listener_reverb
