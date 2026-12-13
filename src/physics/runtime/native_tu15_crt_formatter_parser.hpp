#pragma once

#include "physics/runtime/native_tu15_crt_parser_conversion.hpp"
#include "physics/runtime/native_tu15_crt_parser_count.hpp"
#include "physics/runtime/native_tu15_crt_parser_emission.hpp"
#include "physics/runtime/native_tu15_crt_parser_float.hpp"
#include "physics/runtime/native_tu15_crt_parser_frame.hpp"
#include "physics/runtime/native_tu15_crt_parser_grammar.hpp"
#include "physics/runtime/native_tu15_crt_parser_integer.hpp"
#include "physics/runtime/native_tu15_crt_parser_radix.hpp"
#include "physics/runtime/native_tu15_crt_parser_text_finalize.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit, class Repeat, class Span,
         class Convert, class Free, class Divide, class Route>
void run_formatter_parser(State& state, Emit emit, Repeat repeat, Span span,
                         Convert convert, Free release, Divide divide, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    auto stage = decode_parser_state<Literal, Image>(state, pc(0x32d258u));
    while (stage) {
        std::uint32_t continuation;
        switch (*stage) {
        case pc(0x32d44au): case pc(0x32d2ccu): case pc(0x32d2e9u): case pc(0x32d335u):
        case pc(0x32d370u): case pc(0x32d379u): case pc(0x32d3b1u):
            continuation = apply_parser_grammar<Literal, Image>(state, *stage, emit);
            break;
        case pc(0x32d483u): {
            auto conversion = collect_parser_conversion<Literal, Image>(state, convert);
            switch (conversion) {
            case pc(0x32d509u): case pc(0x32d513u):
                conversion = stage_parser_float<Literal, Image>(state, conversion, route);
                if (conversion != pc(0x32d6d9u))
                    throw std::runtime_error("Unexpected native CRT parser float continuation");
                break;
            case pc(0x32d585u): case pc(0x32d589u): case pc(0x32d760u):
            case pc(0x32d763u): case pc(0x32d78cu):
                conversion = collect_parser_integer<Literal, Image>(state, conversion);
                if (conversion != pc(0x32d7d0u) && conversion != pc(0x32d7f8u))
                    throw std::runtime_error("Unexpected native CRT parser radix continuation");
                conversion = stage_parser_integer<Literal, Image>(state, conversion, divide);
                if (conversion != pc(0x32d8a5u) && conversion != pc(0x32d8a8u))
                    throw std::runtime_error("Unexpected native CRT parser integer continuation");
                break;
            case pc(0x32d7a6u):
                conversion = write_parser_count<Literal, Image>(state);
                if (conversion != pc(0x32d997u))
                    throw std::runtime_error("Unexpected native CRT parser count continuation");
                break;
            default:
                break;
            }
            switch (conversion) {
            case pc(0x32d5b3u): case pc(0x32d5c3u): case pc(0x32d5d1u): case pc(0x32d6d9u): case pc(0x32d8a5u):
                conversion = finalize_parser_text<Literal, Image>(state, conversion);
                if (conversion != pc(0x32d8a8u))
                    throw std::runtime_error("Unexpected native CRT parser text continuation");
                break;
            case pc(0x32d8a8u): case pc(0x32d997u):
                break;
            default:
                throw std::runtime_error("Unexpected native CRT parser conversion continuation");
            }
            continuation = emit_parsed_conversion<Literal, Image>(state, conversion, repeat, span, convert, release);
            break;
        }
        default:
            throw std::runtime_error("Unexpected native CRT parser frame continuation");
        }
        if (continuation != pc(0x32d9aau))
            throw std::runtime_error("Unexpected native CRT parser format continuation");
        stage = decode_parser_state<Literal, Image>(state, continuation);
    }
}

} // namespace halo2::native_tu15_crt_stdio
