#pragma once
// Pure domain logic for TU1.5 portal volume intersection collector (135290).
// Iterates over all pairs of portal frustums across two matching cluster
// entries (outer loop over set B, inner loop over set A), checks collector
// capacity, calls 1677B0 to intersect each pair, and records hits into the
// collector (updating first-hit slot and per-layer counts). Returns whether
// any intersection succeeded (or false immediately on collector overflow).
#include <cstdint>

namespace halo2::native_light_portal_collect_intersections {

inline constexpr std::uint32_t kFrameBytes = 0x10u;
inline constexpr std::uint32_t kClusterRecordsOffset = 0xa6eu;
inline constexpr std::uint32_t kClusterRecordStride = 0x1au;
inline constexpr std::uint32_t kSortedIndicesOffset = 0x1770u;
inline constexpr std::uint32_t kVolumeArrayOffset = 0x1974u;
inline constexpr std::uint32_t kVolumeStride = 0x108u;
inline constexpr std::uint32_t kResultStride = 0x9cu;
inline constexpr std::uint32_t kPortalRecStride = 0x1bcu;
inline constexpr std::uint32_t kIntersectVolumesTarget = 0x1677b0u;

namespace light_portal_collect_intersections {
enum class Outcome : unsigned {
    empty_outer,
    empty_inner,
    overflow_early_exit,
    completed_no_hits,
    completed_with_hits,
};

template<class Port>
Outcome collect(Port &port) {
    if (!port.begin_collect()) {
        return Outcome::empty_outer;
    }
    bool entered_inner = false;
    bool any_hit = false;
    bool first_outer = true;
    for (;;) {
        if (!first_outer) port.reload_outer_state();
        first_outer = false;
        if (port.begin_inner_loop()) {
            entered_inner = true;
            bool first_inner = true;
            for (;;) {
                if (!first_inner) port.reload_inner_state();
                first_inner = false;
                if (port.collector_at_capacity()) {
                    port.finish_overflow();
                    return Outcome::overflow_early_exit;
                }
                if (port.intersect_pair_and_record()) {
                    any_hit = true;
                }
                if (!port.advance_inner()) {
                    break;
                }
            }
            port.finish_inner_loop();
        }
        if (!port.advance_outer()) {
            break;
        }
    }
    port.finish_normal();
    if (!entered_inner) return Outcome::empty_inner;
    return any_hit ? Outcome::completed_with_hits : Outcome::completed_no_hits;
}
} // namespace light_portal_collect_intersections

} // namespace halo2::native_light_portal_collect_intersections
