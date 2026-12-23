#pragma once
// Pure native domain logic for object loop audio mark-audible-clusters (18F900).
#include <cstdint>

namespace halo2::native_object_loop_audio_mark_audible_clusters {

namespace globals {
inline constexpr std::uint32_t kClusterDistanceLimit = 0x46a26cu;
inline constexpr std::uint32_t kBspStatePtr = 0x4ecc18u;
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
inline constexpr std::uint32_t kAudibleClusterBits = 0x55d730u;
} // namespace globals

inline constexpr std::uint32_t kClusterDistanceTarget = 0x253070u;
inline constexpr std::uint32_t kClusterCountOff = 0x9cu;
inline constexpr std::uint32_t kListenerBaseOff = 0x8cu;
inline constexpr std::uint32_t kListenerStride = 0x48u;
inline constexpr std::uint32_t kMaxListeners = 4u;

struct object_loop_audio_mark_audible_clusters {
    enum class Outcome : unsigned {
        no_active_listeners,
        clusters_outside_limit,
        clusters_marked_audible,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.clear_and_mark_clusters();
    }
};

} // namespace halo2::native_object_loop_audio_mark_audible_clusters
