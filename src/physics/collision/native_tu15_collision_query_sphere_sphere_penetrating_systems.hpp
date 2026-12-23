#pragma once
// Pure domain logic for TU1.5 Havok sphere-sphere penetration test (2F9D70).
// Computes squared distance between sphere centers via SSE, compares against
// (rA + rB)^2 in x87, and invokes collector->addCdBodyPair (vtable+4) when penetrating,
// bracketed by optional RDTSC profiler trace entries [0x48C974]/[0x48C978].
#include <cstdint>

namespace halo2::native_collision_query_sphere_sphere_penetrating {

namespace globals {
inline constexpr std::uint32_t kProfilerCursor = 0x48c974u;
inline constexpr std::uint32_t kProfilerLimit = 0x48c978u;
inline constexpr std::uint32_t kProfilerTagBegin = 0x41cda0u;
inline constexpr std::uint32_t kProfilerTagEnd = 0x41c394u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x8u;
inline constexpr std::uint32_t kProfilerEntryStride = 0xcu;
inline constexpr std::uint32_t kVtableAddPairOff = 0x4u;

namespace collision_query_sphere_sphere_penetrating {
enum class Outcome : unsigned {
    separated_unprofiled,
    separated_profiled,
    penetrating_unprofiled,
    penetrating_profiled,
};

template<class Port>
Outcome run(Port &port) {
    const bool prof_begin = port.prologue_and_profile_begin();
    const bool hit = port.test_spheres();
    if (hit) {
        port.report_penetration();
    }
    const bool prof_end = port.profile_end_and_epilogue();
    const bool prof = prof_begin || prof_end;
    if (hit) {
        return prof ? Outcome::penetrating_profiled : Outcome::penetrating_unprofiled;
    }
    return prof ? Outcome::separated_profiled : Outcome::separated_unprofiled;
}
} // namespace collision_query_sphere_sphere_penetrating

} // namespace halo2::native_collision_query_sphere_sphere_penetrating
