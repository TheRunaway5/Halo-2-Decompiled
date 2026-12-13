#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "rendering/renderer/native_tu15_virtual_alloc_observed.hpp"

namespace halo2::native_legacy_virtual_alloc_wrapper {

struct Addresses {
    SourcePhysicsContactImage image;

    constexpr std::uint32_t store(std::uint32_t site) const { return site - 0x3b50u; }
    constexpr std::uint32_t observation(std::uint32_t site) const {
        return image == SourcePhysicsContactImage::MapPack11 ? store(site) : site;
    }
    constexpr std::uint32_t continuation(std::uint32_t site) const { return observation(site); }
    constexpr std::uint32_t import_cell() const {
        return image == SourcePhysicsContactImage::MapPack11 ? 0x417c34u : 0x41b6d4u;
    }
    constexpr std::uint32_t status_target() const {
        return image == SourcePhysicsContactImage::MapPack11 ? 0x2d81d4u : 0x2dbc84u;
    }
};

template<class State, class Dispatch>
void run(State &state, SourcePhysicsContactImage image, Dispatch dispatch) {
    const Addresses addresses{image};
    native_virtual_alloc_wrapper_detail::run_observed<false>(state, dispatch,
        [&](auto &child) { dispatch(child, addresses.status_target(), addresses.store(0x33b3cfu)); },
        addresses);
}

} // namespace halo2::native_legacy_virtual_alloc_wrapper
