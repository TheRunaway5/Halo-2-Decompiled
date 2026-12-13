#pragma once

#include "physics/runtime/native_tu15_crt_bounded_formatter.hpp"
#include "physics/runtime/native_tu15_crt_character_conversion.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_crt_formatter_flush.hpp"
#include "physics/runtime/native_tu15_crt_formatter_output.hpp"
#include "physics/runtime/native_tu15_crt_formatter_parser.hpp"
#include "platform/native_mappack11_crt_float_format.hpp"
#include "platform/native_mappack11_crt_float_initialize.hpp"
#include "platform/native_mappack11_crt_float_parse.hpp"
#include "platform/native_mappack11_crt_float_registration.hpp"
#include "platform/native_tu15_crt_character.hpp"

namespace halo2::native_mappack11_crt_float {

template<bool Literal, class State, class Required>
void format_narrow_buffer(State& state, Required required) {
    using namespace native_tu15_crt_stdio;
    constexpr auto image = SourcePhysicsContactImage::MapPack11;
    const auto numeric_child = [&](auto& owner, auto target, auto origin) {
        required(owner,target,origin);
    };
    const auto route = [&](auto& owner, auto target, auto origin) {
        switch (target) {
        case 0x32e2a0u:
            format(owner, numeric_child);
            break;
        case 0x32def5u:
            native_tu15_crt_float::ensure_decimal_point<image>(owner, [](auto& child, auto target, auto) {
                if (target == 0x327e1du) native_tu15_crt_character::lowercase<image>(child);
                else if (target == 0x32b4ecu) native_tu15_crt_character::classify<image>(child);
                else throw std::runtime_error("Unexpected MapPack11 decimal separator child");
            });
            break;
        case 0x32df4du:
            native_tu15_crt_float::trim_fraction<image>(owner);
            break;
        default:
            required(owner,target,origin);
            break;
        }
    };

    const auto flush = [&](auto& owner) {
        flush_character<Literal,image>(owner,
            descriptor_device_flag<Literal,image,State>,
            [&](auto& child) { required(child,0x32ca74u,0x3295b0u); },
            [&](auto& child) {
                const auto continuation = physics_step_detail::r(child.memory,child.gp[4]);
                if (continuation == 0x3295deu) required(child,0x32cf51u,0x3295d9u);
                else if (continuation == 0x329631u) required(child,0x32cf51u,0x32962cu);
                else throw std::runtime_error("Unexpected MapPack11 flush write return");
            },
            [&](auto& child) { required(child,0x32dd90u,0x329611u); });
    };
    const auto emit = [&](auto& owner) { emit_character<Literal,image>(owner,flush); };
    const auto repeat = [&](auto& owner) { emit_repeat<Literal,image>(owner,emit); };
    const auto span = [&](auto& owner) { emit_span<Literal,image>(owner,emit); };
    const auto convert = [&](auto& owner) {
        native_tu15_crt_character_conversion::to_byte<Literal,image>(owner,required);
    };
    const auto release = [&](auto& owner) { required(owner,0x32b221u,0x329e30u); };
    const auto parse = [&](auto& owner) {
        run_formatter_parser<Literal,image>(owner,emit,repeat,span,convert,release,
            native_tu15_crt_integer::divide_unsigned_64<Literal,image,State>,route);
    };
    format_bounded_buffer<Literal,image>(state,parse,flush);
}

// Compare the actual shared constructor pointer and all six cells before
// publication. The caller supplies the original cdecl constructor argument.
template<class State>
void construct_cold_narrow_formatters(State& state) {
    const auto &memory = state.memory;
    if (physics_step_detail::r(memory,0x469448u) != 0x329088u)
        throw std::runtime_error("Unexpected MapPack11 floating formatter constructor");
    for (auto slot = 0x469bc0u; slot != 0x469bd8u; slot += 4u)
        if (physics_step_detail::r(memory,slot) != 0x32f977u)
            throw std::runtime_error("MapPack11 floating formatter table must be cold");
    construct_formatters(state, [](auto& owner, auto target, auto site) {
        if (target != 0x32b1f3u || site != 0x329094u)
            throw std::runtime_error("Unexpected MapPack11 floating formatter initializer");
        initialize_float_control(owner);
    });
}

} // namespace halo2::native_mappack11_crt_float
