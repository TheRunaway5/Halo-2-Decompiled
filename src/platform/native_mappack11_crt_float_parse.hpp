#pragma once

#include "platform/native_tu15_crt_character.hpp"
#include "platform/native_tu15_crt_float_scan.hpp"

namespace halo2::native_mappack11_crt_float {

template<class State, class Required>
void parse_result(State& state, Required required) {
    using namespace native_tu15_crt_float;
    constexpr auto image = SourcePhysicsContactImage::MapPack11;
    constexpr auto code_offset = 0x3b70u;
    const auto scan = [&](State& child) {
        scan_decimal<image>(child, required, [](const auto&, auto actual) { return actual + code_offset; });
    };
    const auto parse = [&]<FloatWidth Width>(State& child) {
        parse_then_convert<Width, image>(child, scan, [](State& convert) {
            convert_float_width<Width, image>(convert, encode_binary_float<image, State>);
        });
    };
    parse_float_result<image>(state,
        [&](State& child) { parse.template operator()<FloatWidth::binary64>(child); },
        [&](State& child) { parse.template operator()<FloatWidth::binary32>(child); });
}

} // namespace halo2::native_mappack11_crt_float
