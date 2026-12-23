#pragma once
// Pure domain logic for TU1.5 2D gift-wrapping convex hull index builder (243140).
// Verifies 2D affine span via 242E70 (returning 0 if dim != 2), selects the
// minimum-Y / minimum-X anchor vertex, runs Jarvis march using atan2 (FPATAN)
// and Euclidean distance (FSQRT) until returning to the start vertex (or
// collapsing a repeated index via memmove 32A990 if max iterations reached),
// and returns the number of hull vertex indices emitted.
#include <cstdint>

namespace halo2::native_light_portal_convex_hull_indices_2d {

namespace globals {
inline constexpr std::uint32_t kLargeFloat = 0x45695cu;
inline constexpr std::uint32_t kEpsilonFloat = 0x46a0ecu;
inline constexpr std::uint32_t kNegEpsilonFloat = 0x46a30cu;
inline constexpr std::uint32_t kMinDistFloat = 0x46a38cu;
inline constexpr std::uint32_t kMinInitDistFloat = 0x44aac8u;
inline constexpr std::uint32_t kTwoPiFloat = 0x56d310u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x14u;
inline constexpr std::uint32_t kPointSetDimTarget = 0x242e70u;
inline constexpr std::uint32_t kMemmoveTarget = 0x32a990u;

namespace light_portal_convex_hull_indices_2d {
enum class Outcome : unsigned {
    non_2d_degenerate,
    closed_by_index_match,
    closed_by_epsilon_proximity,
    max_iters_no_duplicate,
    max_iters_dedup_cycle,
};

template<class Port>
Outcome build_indices(Port &port) {
    if (!port.prologue_and_check_2d()) {
        return Outcome::non_2d_degenerate;
    }
    port.find_lowest_leftmost_anchor();
    const int march_res = port.run_jarvis_march();
    if (march_res == 0) {
        port.epilogue_closed();
        return Outcome::closed_by_index_match;
    }
    if (march_res == 1) {
        port.epilogue_closed();
        return Outcome::closed_by_epsilon_proximity;
    }
    const bool collapsed = port.scan_and_collapse_duplicate_cycle();
    return collapsed ? Outcome::max_iters_dedup_cycle : Outcome::max_iters_no_duplicate;
}
} // namespace light_portal_convex_hull_indices_2d

} // namespace halo2::native_light_portal_convex_hull_indices_2d
