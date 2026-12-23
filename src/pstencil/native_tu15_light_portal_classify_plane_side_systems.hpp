#pragma once
// Pure domain logic for TU1.5 portal plane side classification (176720).
// Evaluates signed plane distance d = dot(view_origin, plane.normal) - plane.d.
// If |d| > epsilon (double at 0x46A598), marks *out_hit = 0 and classifies by
// mode (EBX) and sign of d (0, 1, 2, or 3). Otherwise delegates to the near-
// plane containment test (1767A0), stores its result in *out_hit, and returns
// 0 (missed with mode <= 0) or 3 (hit or mode > 0).
#include <cstdint>

namespace halo2::native_light_portal_classify_plane_side {

namespace globals {
inline constexpr std::uint32_t kPlaneEpsilonDouble = 0x46a598u;
} // namespace globals

inline constexpr std::uint32_t kNearPlaneCheckTarget = 0x1767a0u;

namespace light_portal_classify_plane_side {
enum class Outcome : unsigned {
    far_nonpositive_mode,
    far_low_mode,
    far_negative_side,
    far_nonnegative_side,
    near_hit,
    near_miss_nonpositive_mode,
    near_miss_positive_mode,
};

template<class Port>
Outcome classify(Port &port) {
    if (port.evaluate_plane_distance_is_far()) {
        port.clear_hit_flag();
        if (!port.mode_is_positive()) {
            port.return_code_0();
            return Outcome::far_nonpositive_mode;
        }
        if (port.mode_is_below_3()) {
            port.return_code_3();
            return Outcome::far_low_mode;
        }
        if (port.spilled_distance_is_negative()) {
            port.return_code_1();
            return Outcome::far_negative_side;
        }
        port.return_code_2();
        return Outcome::far_nonnegative_side;
    }
    if (port.invoke_near_plane_test()) {
        port.return_code_3();
        return Outcome::near_hit;
    }
    if (!port.mode_is_positive_after_miss()) {
        port.return_code_0();
        return Outcome::near_miss_nonpositive_mode;
    }
    port.return_code_3();
    return Outcome::near_miss_positive_mode;
}
} // namespace light_portal_classify_plane_side

} // namespace halo2::native_light_portal_classify_plane_side
