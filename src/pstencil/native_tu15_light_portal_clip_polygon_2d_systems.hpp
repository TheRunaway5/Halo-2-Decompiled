#pragma once
// Pure domain logic for TU1.5 Sutherland-Hodgman 2D polygon clipper (2435A0).
// Clips a subject 2D polygon (DX count, ECX verts) against every edge of a
// clip 2D polygon ([ESP+4] count, [ESP+8] verts) using two 4096-byte ping-pong
// stack buffers (allocated via __chkstk 0x32A660). Each valid clip edge builds
// a normalized 2D half-plane and calls 243720; degenerate edges copy the polygon
// unchanged. Returns resulting vertex count or -1 if 243720 aborts.
#include <cstdint>

namespace halo2::native_light_portal_clip_polygon_2d {

namespace globals {
inline constexpr std::uint32_t kOneFloat = 0x46a0d0u;
inline constexpr std::uint32_t kEpsilonFloat = 0x46a0ecu;
inline constexpr std::uint32_t kChkstkTarget = 0x32a660u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x2014u;
inline constexpr std::uint32_t kClipHalfPlaneTarget = 0x243720u;

namespace light_portal_clip_polygon_2d {
enum class Outcome : unsigned {
    empty_clip_poly,
    empty_subject_poly,
    clipped_normal,
    clipped_with_degenerate_edge,
    aborted_sentinel,
};

template<class Port>
Outcome clip(Port &port) {
    if (!port.prologue_and_check_clip_count()) {
        port.epilogue_normal();
        return Outcome::empty_clip_poly;
    }
    bool first = true;
    bool clipped_any = false;
    bool copied_degenerate = false;
    for (;;) {
        if (!first) port.reload_clip_count();
        first = false;
        if (!port.check_subject_count()) {
            port.epilogue_normal();
            return clipped_any ? Outcome::clipped_normal : Outcome::empty_subject_poly;
        }
        port.select_edge_and_output_buffer();
        if (port.build_edge_halfplane()) {
            clipped_any = true;
            if (port.clip_against_halfplane_aborted()) {
                port.epilogue_abort();
                return Outcome::aborted_sentinel;
            }
        } else {
            copied_degenerate = true;
            port.copy_unchanged_to_output();
        }
        if (!port.advance_clip_edge()) {
            break;
        }
    }
    port.epilogue_normal();
    return copied_degenerate ? Outcome::clipped_with_degenerate_edge : Outcome::clipped_normal;
}
} // namespace light_portal_clip_polygon_2d

} // namespace halo2::native_light_portal_clip_polygon_2d
