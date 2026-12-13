#pragma once

#include "platform/native_tu15_crt_float_text.hpp"

namespace halo2::native_mappack11_crt_float {

template<class State, class Required>
void format(State& state, Required required) {
    using namespace native_tu15_crt_float;
    constexpr auto image = SourcePhysicsContactImage::MapPack11;
    format_float<image>(state,
        [&](auto& child) { print_scientific<image>(child, required); },
        [&](auto& child) { print_fixed<image>(child, required); },
        [&](auto& child) { print_general<image>(child, required); });
}

} // namespace halo2::native_mappack11_crt_float
