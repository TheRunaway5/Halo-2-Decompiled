#pragma once
// Pure domain logic for TU1.5 portal 2D polygon clip wrapper (1761E0).
// Clips a source 2D polygon against a clip polygon via 2435A0 (max 64 vertices,
// epsilon 1e-4f). If clipping returns -1 (no clip / passthrough), copies the
// source polygon verbatim into the destination buffer. Returns whether the
// resulting polygon has at least 3 vertices.
#include <cstdint>

namespace halo2::native_light_portal_clip_polygon {

inline constexpr std::uint32_t kCountOffset = 0x10u;
inline constexpr std::uint32_t kVerticesOffset = 0x14u;
inline constexpr std::uint32_t kMaxOutputVertices = 0x40u;
inline constexpr std::uint32_t kClipEpsilonBits = 0x38d1b717u; // 1e-4f
inline constexpr std::uint32_t kUnchangedSentinel = 0xffffu;
inline constexpr std::uint32_t kMinValidVertices = 3u;
inline constexpr std::uint32_t kClipPolygonsTarget = 0x2435a0u;

namespace light_portal_clip_polygon {
enum class Outcome : unsigned {
    clipped_valid,
    clipped_degenerate,
    fallback_copy_valid,
    fallback_copy_degenerate,
};

template<class Port>
Outcome clip(Port &port) {
    const bool fell_back = port.invoke_clip_and_check_sentinel();
    if (fell_back) {
        port.copy_source_polygon_to_dest();
    }
    const bool valid = port.finalize_valid_check();
    if (fell_back) {
        return valid ? Outcome::fallback_copy_valid : Outcome::fallback_copy_degenerate;
    }
    return valid ? Outcome::clipped_valid : Outcome::clipped_degenerate;
}
} // namespace light_portal_clip_polygon

} // namespace halo2::native_light_portal_clip_polygon
