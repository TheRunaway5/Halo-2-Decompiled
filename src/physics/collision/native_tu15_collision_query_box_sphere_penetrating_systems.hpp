#pragma once
// Pure domain logic for TU1.5 Havok box-sphere penetration test (2FC3E0).
// Transforms sphere center into box local space via 2E46E0, clamps to box half-extents,
// transforms closest box point back to world space, compares squared distance against
// (rBox + rSphere)^2 in x87, and invokes collector->addCdBodyPair (vtable+4) if penetrating.
#include <cstdint>

namespace halo2::native_collision_query_box_sphere_penetrating {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cea0u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41c394u;
inline constexpr std::uint32_t kSignMask = 0x461960u;
inline constexpr std::uint32_t kAbsMask = 0x461950u;
} // namespace globals

inline constexpr std::uint32_t kInverseTransformPointTarget = 0x2e46e0u;
inline constexpr std::uint32_t kFrameBytes = 0x24u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kVtableAddPairOff = 0x4u;

namespace collision_query_box_sphere_penetrating {
enum class Outcome : unsigned {
    separated_unprofiled,
    separated_profiled,
    penetrating_unprofiled,
    penetrating_profiled,
};

template<class Port>
Outcome run(Port &port) {
    const bool p0 = port.prologue_and_profile_begin();
    const bool hit = port.test_box_sphere();
    if (hit) {
        port.report_penetration();
    }
    const bool p1 = port.profile_end_and_epilogue();
    const bool prof = p0 || p1;
    if (hit) {
        return prof ? Outcome::penetrating_profiled : Outcome::penetrating_unprofiled;
    }
    return prof ? Outcome::separated_profiled : Outcome::separated_unprofiled;
}
} // namespace collision_query_box_sphere_penetrating

} // namespace halo2::native_collision_query_box_sphere_penetrating
