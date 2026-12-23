#pragma once
// Pure domain logic for TU1.5 2D convex hull deduplicate & emit (243040).
// Copies up to 48 2D points onto the stack, removes pairwise duplicates within
// epsilon (0x46A0EC) via swap-with-last, invokes the 2D convex hull builder
// (243140), and copies the resulting hull vertices into the output array when
// the hull has at least 3 vertices (otherwise returns 0).
#include <cstdint>

namespace halo2::native_light_portal_build_hull_2d {

namespace globals {
inline constexpr std::uint32_t kEpsilonFloat = 0x46a0ecu;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x1e0u;
inline constexpr std::uint32_t kMaxPoints = 0x30u;
inline constexpr std::uint32_t kHullIndicesTarget = 0x243140u;

namespace light_portal_build_hull_2d {
enum class Outcome : unsigned {
    single_or_empty_input,
    hull_degenerate,
    hull_valid_no_dedup,
    hull_valid_with_dedup,
    clamped_over_max,
};

template<class Port>
Outcome build(Port &port) {
    const bool clamped = port.copy_points_to_stack();
    bool ran_dedup = false;
    bool removed_any = false;
    if (port.has_at_least_two_points()) {
        ran_dedup = true;
        removed_any = port.deduplicate_points();
    }
    const bool valid_hull = port.compute_and_emit_hull();
    if (clamped) return Outcome::clamped_over_max;
    if (!ran_dedup) return Outcome::single_or_empty_input;
    if (!valid_hull) return Outcome::hull_degenerate;
    return removed_any ? Outcome::hull_valid_with_dedup : Outcome::hull_valid_no_dedup;
}
} // namespace light_portal_build_hull_2d

} // namespace halo2::native_light_portal_build_hull_2d
