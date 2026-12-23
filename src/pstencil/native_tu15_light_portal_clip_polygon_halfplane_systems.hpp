#pragma once
// Pure domain logic for TU1.5 2D polygon half-plane clipper (243720).
// Clips an AX-vertex 2D polygon (at ECX) against half-plane (nx, ny, d) at EBX
// with tolerance in XMM1, writing up to [EBP+8] vertices into [EBP+0xC].
// Handles in-place aliasing via a stack copy, fast-paths all-inside (copy all)
// and all-outside (return 0), and otherwise runs Sutherland-Hodgman edge
// clipping with denominator guard against [0x46A30C, 0x46A0EC].
#include <cstdint>

namespace halo2::native_light_portal_clip_polygon_halfplane {

namespace globals {
inline constexpr std::uint32_t kNegEpsilonFloat = 0x46a30cu;
inline constexpr std::uint32_t kPosEpsilonFloat = 0x46a0ecu;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x618u;

namespace light_portal_clip_polygon_halfplane {
enum class Outcome : unsigned {
    all_inside_direct,
    all_inside_aliased,
    all_outside,
    split_clipped,
    split_with_degenerate_edge_or_cap,
};

template<class Port>
Outcome clip(Port &port) {
    const bool aliased = port.prologue_and_copy_if_aliased();
    port.classify_vertices();
    if (port.no_outside_vertices()) {
        port.copy_all_and_epilogue();
        return aliased ? Outcome::all_inside_aliased : Outcome::all_inside_direct;
    }
    if (port.no_inside_vertices()) {
        port.return_zero_and_epilogue();
        return Outcome::all_outside;
    }
    const bool hit_guard = port.clip_edges_and_epilogue();
    return hit_guard ? Outcome::split_with_degenerate_edge_or_cap : Outcome::split_clipped;
}
} // namespace light_portal_clip_polygon_halfplane

} // namespace halo2::native_light_portal_clip_polygon_halfplane
