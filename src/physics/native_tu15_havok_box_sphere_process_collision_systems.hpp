#pragma once
// Pure domain logic for Havok box-sphere collision processing (2FBBA0).
// Computes box-sphere closest contact point/normal (clamped exterior or
// minimum-penetration interior axis), updates the contact manifold via the
// contact manager vtable, and records optional Havok profiler RDTSC brackets.
#include <cstdint>

namespace halo2::native_havok_box_sphere_process_collision {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cea0u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41c394u;
inline constexpr std::uint32_t kVecAbsMask = 0x461950u;
inline constexpr std::uint32_t kVecSignMask = 0x461960u;
inline constexpr std::uint32_t kZeroFloat = 0x46a0e8u;
inline constexpr std::uint32_t kGrowArrayTarget = 0x2e3250u;
inline constexpr std::uint32_t kTransformInvPosTarget = 0x2e46e0u;
} // namespace globals

inline constexpr std::uint32_t kFrameAllocBytes = 0x34u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kContactRecordStride = 0x30u;
inline constexpr std::uint32_t kInvalidContactId = 0xffffu;
inline constexpr std::uint32_t kCapacityMask = 0x7fffffffu;
inline constexpr std::uint32_t kFloatThreeBits = 0x40400000u;
inline constexpr std::uint32_t kFloatHalfBits = 0x3f000000u;

struct HavokArrayHeader {
    std::uint32_t data;
    std::uint32_t size;
    std::uint32_t capacity_and_flags;
};

struct CollisionBodyRef {
    std::uint32_t shape;
    std::uint32_t pad_04;
    std::uint32_t motion_state;
};

struct CollisionInput {
    std::uint32_t pad_00[2];
    std::uint32_t tolerance;
};

struct CollisionOutput {
    std::uint32_t contact_array;
};

struct BoxSphereAgent {
    std::uint32_t vtable;
    std::uint32_t pad_04;
    std::uint32_t contact_mgr;
    std::uint16_t contact_id;
};

namespace box_sphere_process_collision {
enum class Outcome : unsigned {
    exterior_hit_new,
    exterior_hit_reuse,
    exterior_hit_full,
    exterior_miss_keep,
    exterior_miss_remove,
    interior_x_axis,
    interior_y_axis,
    interior_z_axis,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.prologue_and_profile_begin();
    frame.ensure_contact_slot_and_transform_sphere();
    const bool is_exterior = frame.compute_box_clamp_and_test_exterior();

    Outcome outcome = Outcome::interior_z_axis;
    if (is_exterior) {
        if (!frame.compute_exterior_distance_within_tolerance()) {
            const bool removed = frame.discard_contact_and_maybe_remove_id();
            frame.profile_end_and_epilogue();
            return removed ? Outcome::exterior_miss_remove : Outcome::exterior_miss_keep;
        }
        frame.compute_exterior_world_normal();
        const unsigned contact_mode = frame.write_contact_point_and_commit_id();
        outcome = (contact_mode == 0u) ? Outcome::exterior_hit_new
                : (contact_mode == 1u) ? Outcome::exterior_hit_reuse
                                       : Outcome::exterior_hit_full;
    } else {
        const unsigned axis = frame.compute_interior_axis_normal_and_depth();
        outcome = (axis == 0u) ? Outcome::interior_x_axis
                : (axis == 1u) ? Outcome::interior_y_axis
                               : Outcome::interior_z_axis;
        frame.write_contact_point_and_commit_id();
    }

    frame.profile_end_and_epilogue();
    return outcome;
}
} // namespace box_sphere_process_collision
} // namespace halo2::native_havok_box_sphere_process_collision
