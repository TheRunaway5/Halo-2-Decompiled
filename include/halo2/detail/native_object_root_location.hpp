#pragma once

#include <cstdint>

namespace halo2::native_object_root_location {

inline constexpr std::uint32_t pool=0x4ecbd0u;
inline constexpr std::uint32_t rows_offset=0x44u;
inline constexpr std::uint32_t row_stride=12u;
inline constexpr std::uint32_t object_offset=8u;
inline constexpr std::uint32_t parent_offset=0x14u;
inline constexpr std::uint32_t location_offset=0x28u;
inline constexpr std::uint32_t none=0xffffffffu;

constexpr std::uint32_t index(std::uint32_t handle) {
    return handle&0xffffu;
}

template<class Parent>
std::uint32_t find_root(std::uint32_t handle,Parent parent) {
    auto root=none;
    while (handle!=none) {
        root=handle;
        handle=parent(handle);
    }
    return root;
}

} // namespace halo2::native_object_root_location
