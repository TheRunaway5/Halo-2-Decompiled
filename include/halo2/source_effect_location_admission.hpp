#pragma once
#include <cstdint>

namespace halo2 {
// 17B2EC..17B2FF reads the attachment's marker only for the reserved
// "replace" location. Ordinary groups can have different marker counts.
constexpr std::uint32_t source_effect_attachment_marker_tu15(
    std::uint32_t location,std::uint32_t attachment_marker,bool mcc) noexcept {
    return location==(mcc?0x0700055au:0x0700054eu)?attachment_marker:location;
}

// TU1.5 17D210 passes mode0 to 17DCE0. The iterator admits WORLD and
// unbound FFFF nodes, excluding encoded first-person nodes. Do not collapse
// equal marker names: separate admitted WORLD locations remain separate.
constexpr bool source_effect_world_location_admitted_tu15(std::uint16_t node) noexcept {
    return node==0xffffu || !(node&0x8000u);
}
}
