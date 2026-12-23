#pragma once
// Pure domain logic for TU1.5 2D point-set dimensionality classifier (242E70).
// Inspects BX 2D points (vec2[] at EDI) and returns the affine dimension in AX:
//   -1: empty set
//    0: single point or all points coincident within epsilon (0x46A0EC)
//    1: collinear points (lie on the 2D line formed by the first distinct pair)
//    2: non-collinear points (full 2D span)
#include <cstdint>

namespace halo2::native_light_portal_point_set_dimension {

namespace globals {
inline constexpr std::uint32_t kOneFloat = 0x46a0d0u;
inline constexpr std::uint32_t kEpsilonFloat = 0x46a0ecu;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x18u;

namespace light_portal_point_set_dimension {
enum class Outcome : unsigned {
    empty_set,
    coincident_points,
    degenerate_zero_length_pair,
    collinear_points,
    noncollinear_points,
};

template<class Port>
Outcome classify(Port &port) {
    port.prologue();
    bool saw_degenerate_zero = false;
    while (port.has_more_points()) {
        const int state = port.current_dimension_state();
        if (state == -1) {
            port.record_anchor_point();
        } else if (state == 0) {
            const auto pair_result = port.try_build_line_from_second_point();
            if (pair_result == 2) saw_degenerate_zero = true;
        } else if (state == 1) {
            port.test_point_off_line();
        }
        if (!port.advance_and_continue()) {
            break;
        }
    }
    const int final_dim = port.epilogue();
    if (final_dim < 0) return Outcome::empty_set;
    if (final_dim == 0) return saw_degenerate_zero ? Outcome::degenerate_zero_length_pair : Outcome::coincident_points;
    if (final_dim == 1) return Outcome::collinear_points;
    return Outcome::noncollinear_points;
}
} // namespace light_portal_point_set_dimension

} // namespace halo2::native_light_portal_point_set_dimension
