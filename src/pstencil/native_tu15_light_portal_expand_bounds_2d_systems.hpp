#pragma once
// Pure domain logic for TU1.5 2D bounding box expansion from vertex array (121FB0).
// Expands an axis-aligned 2D bounding box (min_x, max_x, min_y, max_y at EAX)
// to enclose EBX 2D points stored at ESI, using a 4x unrolled loop followed by
// a scalar tail loop.
#include <cstdint>

namespace halo2::native_light_portal_expand_bounds_2d {

namespace light_portal_expand_bounds_2d {
enum class Outcome : unsigned {
    empty_or_nonpositive,
    scalar_only,
    unrolled_exact,
    unrolled_with_tail,
};

template<class Port>
Outcome expand(Port &port) {
    const bool ran_unrolled = port.expand_unrolled_blocks();
    const bool ran_tail = port.expand_scalar_tail();
    if (ran_unrolled) {
        return ran_tail ? Outcome::unrolled_with_tail : Outcome::unrolled_exact;
    }
    return ran_tail ? Outcome::scalar_only : Outcome::empty_or_nonpositive;
}
} // namespace light_portal_expand_bounds_2d

} // namespace halo2::native_light_portal_expand_bounds_2d
