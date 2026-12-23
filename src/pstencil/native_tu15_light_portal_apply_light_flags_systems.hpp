#pragma once
// Pure domain logic for TU1.5 light visibility flag propagation (31650).
// Inspects a light instance and its tag definition flags (0x10000, 0x20000,
// bits 11..13, bit 2) and updates visibility bit masks across the light's
// cluster/receiver lists (ESI+0xC, +0x14, +0x18), marking the light active
// (light+0xF8 = 1.0f, *out_active = 1) when applicable.
#include <cstdint>

namespace halo2::native_light_portal_apply_light_flags {

namespace globals {
inline constexpr std::uint32_t kLightPoolPtr = 0x4ecbdcu;
inline constexpr std::uint32_t kTagTablePtr = 0x4f0414u;
inline constexpr std::uint32_t kOneFloat = 0x46a0d0u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x8u;
inline constexpr std::uint32_t kLightStride = 0x110u;

namespace light_portal_apply_light_flags {
enum class Outcome : unsigned {
    no_flags_active,
    primary_lists_updated,
    secondary_list_updated,
    cluster_masks_updated,
    activated_light_and_marked,
};

template<class Port>
Outcome apply(Port &port) {
    port.prologue_and_lookup_light();
    const bool did_primary = port.update_primary_lists_if_flagged();
    const bool did_secondary = port.update_secondary_list_if_flagged();
    const bool did_masks = port.update_cluster_masks_if_flagged();
    const bool did_activate = port.activate_light_if_flagged();
    port.epilogue();
    if (did_activate) return Outcome::activated_light_and_marked;
    if (did_masks) return Outcome::cluster_masks_updated;
    if (did_secondary) return Outcome::secondary_list_updated;
    if (did_primary) return Outcome::primary_lists_updated;
    return Outcome::no_flags_active;
}
} // namespace light_portal_apply_light_flags

} // namespace halo2::native_light_portal_apply_light_flags
