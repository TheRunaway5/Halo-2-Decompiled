#pragma once

#include "halo2/physics_contact_runtime.hpp"

namespace halo2::native_crt_image {

constexpr bool mappack11_table_heap_call(std::uint32_t site, std::uint32_t target) {
    return target == 0x3293a6u &&
        (site == 0x32d09eu || site == 0x32c8c1u || site == 0x32cd5au);
}

// These three image mappings belong to the authenticated CRT and XAPI bodies.
// Embedded data addresses retain their individual image assignments.
template<SourcePhysicsContactImage Image>
struct Addresses {
    static constexpr bool legacy = Image == SourcePhysicsContactImage::MapPack11;

    static constexpr std::uint32_t crt(std::uint32_t tu15) {
        return legacy ? tu15 - 0x3b70u : tu15;
    }
    static constexpr std::uint32_t xapi(std::uint32_t tu15) {
        return legacy ? tu15 - 0x3ab0u : tu15;
    }

    static constexpr std::uint32_t debugger(std::uint32_t tu15) {
        return legacy ? tu15 - 0x3b50u : tu15;
    }
    static constexpr std::uint32_t data(std::uint32_t tu15, std::uint32_t mappack11) {
        return legacy ? mappack11 : tu15;
    }
};

} // namespace halo2::native_crt_image
