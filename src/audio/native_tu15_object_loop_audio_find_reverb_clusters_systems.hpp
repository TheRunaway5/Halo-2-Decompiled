#pragma once
// Native TU1.5 object loop audio nearby reverb cluster finder (190A80).
#include <cstdint>

namespace halo2::native_object_loop_audio_find_reverb_clusters {

namespace globals {
inline constexpr std::uint32_t kMinDb = 0x455b0cu;
inline constexpr std::uint32_t kLn10 = 0x455b14u;
inline constexpr std::uint32_t kMaxDistance = 0x45695cu;
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kThree = 0x46a0e4u;
inline constexpr std::uint32_t kSmallEps = 0x46a0ecu;
inline constexpr std::uint32_t kTwo = 0x46a11cu;
inline constexpr std::uint32_t kInvTwenty = 0x46a12cu;
inline constexpr std::uint32_t kEpsilon = 0x46a180u;
} // namespace globals

inline constexpr std::uint32_t kSortComparator = 0x18dc40u;
inline constexpr std::uint32_t kSortIndicesTarget = 0x140910u;
inline constexpr std::uint32_t kPortalDistanceTarget = 0x14dd70u;
inline constexpr std::uint32_t kGainToDbTarget = 0x220200u;
inline constexpr std::uint32_t kClusterDistanceTarget = 0x253070u;

struct object_loop_audio_find_reverb_clusters {
    enum class Outcome : unsigned {
        zero_reverb_environments = 0u,
        unvisited_with_count_early_exit = 1u,
        unvisited_sentinel_filled = 2u,
        visited_without_gain_array = 3u,
        visited_with_smoothstep_gain = 4u,
        visited_with_step_gain = 5u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.find_reverb_clusters();
    }
};

} // namespace halo2::native_object_loop_audio_find_reverb_clusters
