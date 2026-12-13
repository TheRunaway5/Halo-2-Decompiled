#pragma once

#include <cstddef>
#include <cstdint>

namespace halo2::native_bsp_sphere_walk_detail {

inline constexpr std::uint32_t leaf_bit = 0x800000u;
inline constexpr std::uint32_t leaf_index_mask = leaf_bit - 1u;
inline constexpr std::uint32_t no_child = 0xffffffffu;
inline constexpr std::uint32_t plane_index_mask = 0x7fffu;
inline constexpr std::uint32_t first_side_plane_mask = ~plane_index_mask;
inline constexpr std::size_t plane_stack_slots = 128;
inline constexpr std::uint32_t result_leaf_capacity = 256;

struct WalkLayout {
    static constexpr std::uint32_t bsp = 0, center = 0x0c, radius = 0x10, output = 0x14;
    static constexpr std::uint32_t depth = 0x18, plane_stack = 0x1c;
    static constexpr std::uint32_t axis = plane_stack + 4u*plane_stack_slots;
    static constexpr std::uint32_t winding = axis+2u, stop = axis+3u;
    static constexpr std::uint32_t projected_u = axis+4u, projected_v = axis+8u;
};

struct BspLayout {
    static constexpr std::uint32_t nodes = 4, planes = 0x0c, leaves = 0x14, references = 0x1c;
    static constexpr std::uint32_t node_stride = 8, plane_stride = 16, leaf_stride = 4, reference_stride = 4;
};

struct ResultLayout {
    static constexpr std::uint32_t leaf_count = 0xc0c, leaves = 0xc10;
};

} // namespace halo2::native_bsp_sphere_walk_detail
