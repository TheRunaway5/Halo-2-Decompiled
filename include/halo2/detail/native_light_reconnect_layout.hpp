#pragma once

#include <cstdint>

namespace halo2::native_light_reconnect_layout {

inline constexpr std::uint32_t datum_mask = 0xffffu;
inline constexpr std::uint32_t pool = 0x4ecbdcu;
inline constexpr std::uint32_t tag_table = 0x4f0414u;
inline constexpr std::uint32_t pool_data = 0x44u;
inline constexpr std::uint32_t record_size = 0x110u;
inline constexpr std::uint32_t flags_offset = 2u;
inline constexpr std::uint32_t definition_offset = 4u;
inline constexpr unsigned tag_index_shift = 4u;
inline constexpr std::uint32_t tag_data = 8u;
inline constexpr std::uint32_t enabled = 2u;
inline constexpr std::uint32_t frame_location = 4u;
inline constexpr std::uint32_t linked = 8u;
inline constexpr std::uint32_t cluster_offset = 0x48u;
inline constexpr std::uint32_t marker_owner_offset = 0x4cu;
inline constexpr std::uint32_t parent_offset = 0x58u;
inline constexpr std::uint32_t center_offset = 0x18u;
inline constexpr std::uint32_t radius_offset = 0x24u;
inline constexpr std::uint32_t location_point_offset = 0x38u;
inline constexpr std::uint32_t location_offset = 0x44u;
inline constexpr std::uint32_t reference_head_offset = 0x10u;
inline constexpr std::uint32_t partition = 0x4ecbe0u;
inline constexpr std::uint32_t invalid = 0xffffffffu;

constexpr std::uint32_t datum_index(std::uint32_t handle) {
    return handle & datum_mask;
}

constexpr std::uint32_t light_offset(std::uint32_t handle) {
    return datum_index(handle) * record_size;
}

} // namespace halo2::native_light_reconnect_layout
