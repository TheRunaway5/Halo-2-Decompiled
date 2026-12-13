#pragma once

#include <cstdint>

namespace halo2::native_bsp_point_leaf {

inline constexpr std::uint32_t nodes_offset=4u;
inline constexpr std::uint32_t planes_offset=12u;
inline constexpr std::uint32_t node_size=8u;
inline constexpr std::uint32_t plane_size=16u;
inline constexpr std::uint32_t branch_bit=0x800000u;
inline constexpr std::uint32_t index_mask=branch_bit-1u;
inline constexpr std::uint32_t none=0xffffffffu;

constexpr std::uint32_t child_offset(unsigned side) {
    return side*3u+1u;
}

constexpr std::uint32_t leaf_index(std::uint32_t reference) {
    return reference==none ? none : reference&index_mask;
}

template<class Step>
std::uint32_t descend(std::uint32_t reference,Step step) {
    do {
        reference=step(reference);
    } while (!(reference&branch_bit));
    return reference;
}

} // namespace halo2::native_bsp_point_leaf
