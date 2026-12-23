#pragma once
// Pure domain logic for Havok box-sphere closest-point query (2FBEC0).
// Evaluates clamped exterior or minimum-penetration interior box-sphere closest
// point/normal, submits the contact to the point collector vtable +4, and
// records optional Havok profiler RDTSC brackets.
#include <cstdint>

namespace halo2::native_havok_box_sphere_get_closest_points {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cea0u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41c394u;
inline constexpr std::uint32_t kVecAbsMask = 0x461950u;
inline constexpr std::uint32_t kVecSignMask = 0x461960u;
inline constexpr std::uint32_t kZeroFloat = 0x46a0e8u;
inline constexpr std::uint32_t kTransformInvPosTarget = 0x2e46e0u;
} // namespace globals

inline constexpr std::uint32_t kFrameAllocBytes = 0x64u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kFloatThreeBits = 0x40400000u;
inline constexpr std::uint32_t kFloatHalfBits = 0x3f000000u;

namespace box_sphere_get_closest_points {
enum class Outcome : unsigned {
    exterior_hit,
    exterior_miss,
    interior_x_axis,
    interior_y_axis,
    interior_z_axis,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.prologue_and_profile_begin();
    frame.transform_sphere_into_box_space();
    const bool is_exterior = frame.compute_box_clamp_and_test_exterior();

    Outcome outcome = Outcome::exterior_hit;
    if (is_exterior) {
        if (!frame.compute_exterior_distance_within_tolerance()) {
            frame.drop_exterior_distance_on_miss();
            frame.profile_end_and_epilogue();
            return Outcome::exterior_miss;
        }
        frame.compute_exterior_world_normal();
        outcome = Outcome::exterior_hit;
    } else {
        const unsigned axis = frame.compute_interior_axis_normal_and_depth();
        outcome = (axis == 0u) ? Outcome::interior_x_axis
                : (axis == 1u) ? Outcome::interior_y_axis
                               : Outcome::interior_z_axis;
    }

    frame.emit_closest_point_to_collector();
    frame.profile_end_and_epilogue();
    return outcome;
}
} // namespace box_sphere_get_closest_points
} // namespace halo2::native_havok_box_sphere_get_closest_points
