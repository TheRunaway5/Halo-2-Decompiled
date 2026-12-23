#pragma once
// Native TU1.5 object loop audio portal arc projection (18D960).
#include <cstdint>

namespace halo2::native_object_loop_audio_project_portal_arc {

namespace globals {
inline constexpr std::uint32_t kTwoPi = 0x44923cu;
inline constexpr std::uint32_t kHalf = 0x46a0ccu;
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kNegOne = 0x46a0dcu;
inline constexpr std::uint32_t kZero = 0x46a0e8u;
inline constexpr std::uint32_t kEpsilon = 0x46a180u;
inline constexpr std::uint32_t kNegPi = 0x46a580u;
} // namespace globals

inline constexpr std::uint32_t kPortalTableOff = 0x60u;
inline constexpr std::uint32_t kPortalDistanceTarget = 0x14dd70u;
inline constexpr std::uint32_t kAsinTarget = 0x32ccd8u;

struct object_loop_audio_project_portal_arc {
    enum class Outcome : unsigned {
        invalid_portal_or_beyond_radius = 0u,
        occluded_flag_zero = 1u,
        projected_direct_wrapped_low = 2u,
        projected_direct_wrapped_high = 3u,
        projected_direct_in_range = 4u,
        projected_attenuated = 5u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.project_portal_arc();
    }
};

} // namespace halo2::native_object_loop_audio_project_portal_arc
