#pragma once

#include "physics/runtime/native_tu15_crt_parser_count.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_conversion.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_emission.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_float.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_frame.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_grammar.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_integer.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_radix.hpp"
#include "physics/runtime/native_tu15_crt_wide_parser_text.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, class State, class Emit, class Repeat, class Span,
         class Convert, class Release, class Divide, class Route>
void run_wide_formatter_parser(State& state, Emit emit, Repeat repeat, Span span,
                              Convert convert, Release release, Divide divide, Route route) {
    auto handler = decode_wide_parser_state<Literal>(state, 0x32db25u);
    while (handler) {
        std::uint32_t continuation;
        switch (*handler) {
        case 0x32dba1u: case 0x32dbbeu: case 0x32dc08u: case 0x32dc44u:
        case 0x32dc4du: case 0x32dc86u: case 0x32dd3bu:
            continuation = apply_wide_parser_grammar<Literal>(state, *handler, emit);
            break;
        case 0x32dd53u: {
            auto conversion = collect_wide_parser_conversion<Literal>(state, convert);
            switch (conversion) {
            case 0x32de03u: case 0x32de0cu:
                conversion = stage_wide_parser_float<Literal>(state, conversion, route);
                if (conversion != 0x32dfdeu)
                    throw std::runtime_error("Unexpected wide CRT parser floating continuation");
                conversion = finish_wide_parser_byte_length<Literal>(state);
                break;
            case 0x32de8eu: case 0x32de92u: case 0x32e01bu:
            case 0x32e052u: case 0x32e059u: case 0x32e085u:
                conversion = collect_wide_parser_integer<Literal>(state, conversion);
                if (conversion != 0x32e0f1u)
                    throw std::runtime_error("Unexpected wide CRT parser radix continuation");
                conversion = stage_wide_parser_integer<Literal>(state, conversion, divide);
                break;
            case 0x32e09fu:
                conversion = write_wide_parser_count<Literal>(state);
                break;
            default:
                break;
            }

            switch (conversion) {
            case 0x32debcu: case 0x32dec3u: case 0x32ded4u: case 0x32e1a4u:
                conversion = finalize_wide_parser_text<Literal>(state, conversion);
                if (conversion == 0x32dfdeu) {
                    conversion = finish_wide_parser_byte_length<Literal>(state);
                    conversion = finalize_wide_parser_text<Literal>(state, conversion);
                }
                break;
            case 0x32e1a7u: case 0x32e29fu:
                break;
            default:
                throw std::runtime_error("Unexpected wide CRT parser conversion continuation");
            }
            continuation = emit_wide_parser_conversion<Literal>(state, conversion, repeat, span, emit,
                                                                 convert, release);
            break;
        }
        default:
            throw std::runtime_error("Unexpected wide CRT parser state handler");
        }
        if (continuation == 0x32e2b1u)
            continuation = emit_wide_parser_conversion<Literal>(state, continuation, repeat, span, emit,
                                                                 convert, release);
        if (continuation != 0x32e2b2u)
            throw std::runtime_error("Unexpected wide CRT parser format continuation");
        handler = decode_wide_parser_state<Literal>(state, continuation);
    }
}

} // namespace halo2::native_tu15_crt_stdio
