#pragma once

#include "physics/runtime/native_tu15_deae0_final_effect_return.hpp"
#include <cstdlib>

namespace halo2::native_deae0_ray_calls {

inline bool reference_mode() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_RAY_CALLS");
        return value && *value;
    }();
    return reference;
}

template<std::uint32_t Site, std::uint32_t ReturnSite, class State, class Child>
inline bool run(State &state, Child child) {
    if (reference_mode() || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    native_deae0_final_effect_return::instruction<Site>(state);
    native_two_bone_solve::push_word(state, Site, ReturnSite);
    child();
    return true;
}
} // namespace halo2::native_deae0_ray_calls
