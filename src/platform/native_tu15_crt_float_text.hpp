#pragma once

#include "platform/native_tu15_crt_float_print.hpp"

namespace halo2::native_tu15_crt_float {

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void shift_string(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &first = state.gp[7];
    auto &flags = state.flags;
    frame.at(0x331b60u);
    flags.logic(frame.text, 4);
    frame.at(0x331b62u);
    if (!flags.zf) {
        frame.at(0x331b64u);
        frame.result = frame.scratch;
        frame.push(0x331b66u, first);
        frame.at(0x331b67u);
        first = frame.result + 1;
        do {
            state.set(2, frame.read(0x331b6au, frame.result, 1), 1, 0);
            frame.at(0x331b6cu);
            frame.result = flags.increment(frame.result, 4, false);
            frame.at(0x331b6du);
            flags.logic(std::uint8_t(frame.cursor), 1);
            frame.at(0x331b6fu);
        } while (!flags.zf);
        frame.at(0x331b71u);
        frame.result = flags.minus(frame.result, first, 4);
        frame.at(0x331b73u);
        frame.result = flags.increment(frame.result, 4, false);
        frame.push(0x331b74u, frame.result);
        frame.push(0x331b75u, frame.scratch);
        frame.at(0x331b76u);
        frame.scratch = flags.plus(frame.scratch, frame.text, 4);
        frame.push(0x331b78u, frame.scratch);
        frame.call(0x331b79u, 0x331b7eu, [&](State &active) {
            required(active, FormatterCall<State, Image>::pc(0x32a990u), frame.pc(0x331b79u));
        });
        frame.discard_arguments(0x331b7eu, 12);
        first = frame.pop(0x331b81u);
    }
    (void)frame.pop(0x331b82u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void copy_rounded_digits(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &precision = state.gp[3];
    auto &digits = state.gp[7];
    auto &flags = state.flags;
    const auto signed_less = [&] { return flags.sf != flags.of; };
    frame.open(0x333349u, 0x33334au);
    frame.cursor = frame.read(0x33334cu, frame.base + 16);
    frame.scratch = frame.read(0x33334fu, frame.cursor + 12);
    frame.push(0x333352u, precision);
    precision = frame.read(0x333353u, frame.base + 12);
    frame.at(0x333356u);
    flags.logic(precision, 4);
    frame.push(0x333358u, frame.text);
    frame.text = frame.read(0x333359u, frame.base + 8);
    frame.push(0x33335cu, digits);
    frame.at(0x33335du);
    digits = frame.text + 1;
    // Reserve a leading zero for carries that extend the digit string.
    frame.store(0x333360u, frame.text, 1, '0');
    frame.at(0x333363u);
    frame.result = digits;
    frame.at(0x333365u);
    if (!flags.zf && !signed_less()) {
        frame.store(0x333367u, frame.base + 8, 4, precision);
        frame.at(0x33336au);
        precision = flags.logic(0, 4);
        do {
            state.set(2, frame.read(0x33336cu, frame.scratch, 1), 1, 0);
            frame.at(0x33336eu);
            flags.logic(std::uint8_t(frame.cursor), 1);
            frame.at(0x333370u);
            if (flags.zf) {
                frame.push(0x333378u, '0');
                frame.cursor = frame.pop(0x33337au);
            } else {
                frame.at(0x333372u);
                frame.cursor = std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(frame.cursor)));
                frame.at(0x333375u);
                frame.scratch = flags.increment(frame.scratch, 4, false);
                frame.at(0x333376u);
            }
            frame.store(0x33337bu, frame.result, 1, std::uint8_t(frame.cursor));
            frame.at(0x33337du);
            frame.result = flags.increment(frame.result, 4, false);
            frame.modify(0x33337eu, frame.base + 8, 4, [&](auto value) {
                return flags.increment(value, 4, true);
            });
            frame.at(0x333381u);
        } while (!flags.zf);
        frame.cursor = frame.read(0x333383u, frame.base + 16);
    }
    frame.at(0x333386u);
    flags.logic(precision, 4);
    frame.store(0x333388u, frame.result, 1, 0);
    frame.at(0x33338bu);
    if (!signed_less()) {
        flags.minus(frame.read(0x33338du, frame.scratch, 1), '5', 1);
        frame.at(0x333390u);
        if (!signed_less()) {
            frame.at(0x333392u);
            for (;;) {
                frame.at(0x333397u);
                frame.result = flags.increment(frame.result, 4, true);
                flags.minus(frame.read(0x333398u, frame.result, 1), '9', 1);
                frame.at(0x33339bu);
                if (!flags.zf) break;
                frame.store(0x333394u, frame.result, 1, '0');
            }
            frame.modify(0x33339du, frame.result, 1, [&](auto value) {
                return flags.increment(value, 1, false);
            });
        }
    }

    flags.minus(frame.read(0x33339fu, frame.text, 1), '1', 1);
    frame.at(0x3333a2u);
    if (flags.zf) {
        frame.modify(0x3333a4u, frame.cursor + 4, 4, [&](auto value) {
            return flags.increment(value, 4, false);
        });
        frame.at(0x3333a7u);
    } else {
        frame.at(0x3333a9u);
        frame.result = digits;
        frame.at(0x3333abu);
        frame.cursor = frame.result + 1;
        do {
            state.set(1, frame.read(0x3333aeu, frame.result, 1), 1, 0);
            frame.at(0x3333b0u);
            frame.result = flags.increment(frame.result, 4, false);
            frame.at(0x3333b1u);
            flags.logic(std::uint8_t(frame.scratch), 1);
            frame.at(0x3333b3u);
        } while (!flags.zf);
        frame.at(0x3333b5u);
        frame.result = flags.minus(frame.result, frame.cursor, 4);
        frame.at(0x3333b7u);
        frame.result = flags.increment(frame.result, 4, false);
        frame.push(0x3333b8u, frame.result);
        frame.push(0x3333b9u, digits);
        frame.push(0x3333bau, frame.text);
        frame.call(0x3333bbu, 0x3333c0u, [&](State &active) {
            required(active, FormatterCall<State, Image>::pc(0x32a990u), frame.pc(0x3333bbu));
        });
        frame.discard_arguments(0x3333c0u, 12);
    }
    digits = frame.pop(0x3333c3u);
    frame.text = frame.pop(0x3333c4u);
    precision = frame.pop(0x3333c5u);
    frame.base = frame.pop(0x3333c6u);
    (void)frame.pop(0x3333c7u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void insert_scientific_punctuation(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &record = state.gp[3];
    auto &destination = state.gp[7];
    auto &flags = state.flags;
    constexpr std::uint32_t decimal_point = native_crt_image::Addresses<Image>::data(0x46e8ecu, 0x46982cu);
    constexpr std::uint32_t exponent_suffix = native_crt_image::Addresses<Image>::data(0x4202acu, 0x41c83cu);
    const auto less = [&] { return flags.sf != flags.of; };
    frame.open(0x331b83u, 0x331b84u);
    flags.minus(frame.read(0x331b86u, frame.base + 20, 1), 0, 1);
    frame.push(0x331b8au, frame.text);
    frame.push(0x331b8bu, destination);
    destination = frame.read(0x331b8cu, frame.base + 8);
    frame.at(0x331b8fu);
    if (!flags.zf) {
        frame.at(0x331b91u);
        frame.result = flags.logic(0, 4);
        flags.minus(frame.read(0x331b93u, frame.base + 12), frame.result, 4);
        frame.at(0x331b96u);
        state.set(0, !flags.zf && !less(), 1, 0);
        frame.at(0x331b99u);
        frame.scratch = flags.logic(0, 4);
        flags.minus(frame.read(0x331b9bu, record), '-', 4);
        frame.at(0x331b9eu);
        state.set(1, flags.zf, 1, 0);
        frame.at(0x331ba1u);
        frame.text = frame.result;
        frame.at(0x331ba3u);
        frame.scratch = flags.plus(frame.scratch, destination, 4);
        frame.call(0x331ba5u, 0x331baau, [&](State &active) { shift_string<Image>(active, required); });
    }
    flags.minus(frame.read(0x331baau, record), '-', 4);
    frame.at(0x331badu);
    frame.result = destination;
    frame.at(0x331bafu);
    if (flags.zf) {
        frame.store(0x331bb1u, destination, 1, '-');
        frame.at(0x331bb4u);
        frame.result = destination + 1;
    }
    destination = frame.read(0x331bb7u, frame.base + 12);
    frame.at(0x331bbau);
    flags.logic(destination, 4);
    frame.at(0x331bbcu);
    if (!flags.zf && !less()) {
        frame.at(0x331bbeu);
        frame.text = frame.result + 1;
        state.set(1, frame.read(0x331bc1u, frame.text, 1), 1, 0);
        frame.store(0x331bc3u, frame.result, 1, std::uint8_t(frame.scratch));
        state.set(1, frame.read(0x331bc5u, decimal_point, 1), 1, 0);
        frame.at(0x331bcbu);
        frame.result = frame.text;
        frame.store(0x331bcdu, frame.result, 1, std::uint8_t(frame.scratch));
    }
    frame.at(0x331bcfu);
    frame.scratch = flags.logic(0, 4);
    flags.minus(frame.read(0x331bd1u, frame.base + 20, 1), std::uint8_t(frame.scratch), 1);
    frame.at(0x331bd4u);
    frame.text = exponent_suffix;
    frame.at(0x331bd9u);
    state.set(1, flags.zf, 1, 0);
    frame.at(0x331bdcu);
    frame.scratch = flags.plus(frame.scratch, frame.result, 4);
    frame.at(0x331bdeu);
    frame.scratch = flags.plus(frame.scratch, destination, 4);
    flags.minus(frame.read(0x331be0u, frame.base + 16), 0, 4);
    frame.at(0x331be4u);
    destination = frame.scratch;
    copy_word_and_advance(frame, 0x331be6u, frame.text, destination);
    copy_word_and_advance<2>(frame, 0x331be7u, frame.text, destination);
    frame.at(0x331be9u);
    if (!flags.zf) frame.store(0x331bebu, frame.scratch, 1, 'E');

    frame.result = frame.read(0x331beeu, record + 12);
    frame.at(0x331bf1u);
    frame.scratch = flags.increment(frame.scratch, 4, false);
    flags.minus(frame.read(0x331bf2u, frame.result, 1), '0', 1);
    frame.at(0x331bf5u);
    if (!flags.zf) {
        frame.result = frame.read(0x331bf7u, record + 4);
        frame.at(0x331bfau);
        frame.result = flags.increment(frame.result, 4, true);
        frame.at(0x331bfbu);
        if (flags.sf) {
            frame.at(0x331bfdu);
            frame.result = flags.minus(0, frame.result, 4);
            frame.store(0x331bffu, frame.scratch, 1, '-');
        }

        struct ExponentPlace {
            unsigned divisor;
            std::uint32_t step, compare, branch, extend, push, pop, divide, write, remainder;
        };
        constexpr ExponentPlace places[]{
            {100, 0x331c02u, 0x331c03u, 0x331c06u, 0x331c08u, 0x331c09u,
                0x331c0bu, 0x331c0cu, 0x331c0eu, 0x331c10u},
            {10, 0x331c12u, 0x331c13u, 0x331c16u, 0x331c18u, 0x331c19u,
                0x331c1bu, 0x331c1cu, 0x331c1eu, 0x331c20u},
        };
        for (const auto &place : places) {
            frame.at(place.step);
            frame.scratch = flags.increment(frame.scratch, 4, false);
            frame.at(place.compare);
            flags.minus(frame.result, place.divisor, 4);
            frame.at(place.branch);
            if (less()) continue;
            frame.at(place.extend);
            frame.cursor = (frame.result & 0x80000000u) ? 0xffffffffu : 0;
            frame.push(place.push, place.divisor);
            frame.text = frame.pop(place.pop);
            frame.at(place.divide);
            state.quotient(frame.text, true);
            frame.modify(place.write, frame.scratch, 1, [&](auto value) {
                return flags.plus(value, std::uint8_t(frame.result), 1);
            });
            frame.at(place.remainder);
            frame.result = frame.cursor;
        }
        frame.modify(0x331c22u, frame.scratch + 1, 1, [&](auto value) {
            return flags.plus(value, std::uint8_t(frame.result), 1);
        });
    }
    frame.result = frame.read(0x331c25u, frame.base + 8);
    destination = frame.pop(0x331c28u);
    frame.text = frame.pop(0x331c29u);
    frame.base = frame.pop(0x331c2au);
    (void)frame.pop(0x331c2bu);
}

template<unsigned Width, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void write_format_padding(FormatterCall<State, Image> &frame, std::uint32_t site, std::uint32_t &output) {
    const auto step = (frame.state.other_flags & 0x400u) ? std::uint32_t(-Width) : Width;
    frame.at(site);
    while (frame.scratch) {
        physics_step_detail::w(frame.state.memory, frame.state.observe, frame.pc(site), output, Width, frame.result);
        output += step;
        --frame.scratch;
        frame.at(site);
    }
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void insert_fixed_punctuation(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &output = state.gp[3];
    auto &record = state.gp[7];
    auto &flags = state.flags;
    constexpr std::uint32_t decimal_point = native_crt_image::Addresses<Image>::data(0x46e8ecu, 0x46982cu);
    const auto less = [&] { return flags.sf != flags.of; };
    const auto shift = [&](auto call, auto ret) {
        frame.call(call, ret, [&](State &active) { shift_string<Image>(active, required); });
    };
    frame.open(0x331c8au, 0x331c8bu);
    frame.push(0x331c8du, output);
    frame.push(0x331c8eu, frame.text);
    frame.push(0x331c8fu, record);
    frame.at(0x331c90u);
    record = frame.result;
    frame.result = frame.read(0x331c92u, record + 4);
    frame.at(0x331c95u);
    frame.result = flags.increment(frame.result, 4, true);
    flags.minus(frame.read(0x331c96u, frame.base + 16, 1), 0, 1);
    frame.at(0x331c9au);
    if (!flags.zf) {
        flags.minus(frame.result, frame.read(0x331c9cu, frame.base + 12), 4);
        frame.at(0x331c9fu);
        if (flags.zf) {
            frame.at(0x331ca1u);
            frame.scratch = flags.logic(0, 4);
            flags.minus(frame.read(0x331ca3u, record), '-', 4);
            frame.at(0x331ca6u);
            state.set(1, flags.zf, 1, 0);
            frame.at(0x331ca9u);
            frame.scratch = flags.plus(frame.scratch, frame.result, 4);
            frame.scratch = flags.plus(frame.scratch, frame.read(0x331cabu, frame.base + 8), 4);
            frame.at(0x331caeu);
            frame.result = frame.scratch;
            frame.store(0x331cb0u, frame.result, 1, '0');
            frame.store(0x331cb3u, frame.result + 1, 1, 0);
        }
    }
    flags.minus(frame.read(0x331cb7u, record), '-', 4);
    output = frame.read(0x331cbau, frame.base + 8);
    frame.at(0x331cbdu);
    if (flags.zf) {
        frame.store(0x331cbfu, output, 1, '-');
        frame.at(0x331cc2u);
        output = flags.increment(output, 4, false);
    }
    frame.result = frame.read(0x331cc3u, record + 4);
    frame.at(0x331cc6u);
    frame.text = flags.logic(0, 4);
    frame.at(0x331cc8u);
    frame.text = flags.increment(frame.text, 4, false);
    frame.at(0x331cc9u);
    flags.logic(frame.result, 4);
    frame.at(0x331ccbu);
    if (!flags.zf && !less()) {
        frame.at(0x331cdau);
        output = flags.plus(output, frame.result, 4);
    } else {
        frame.at(0x331ccdu);
        frame.scratch = output;
        shift(0x331ccfu, 0x331cd4u);
        frame.store(0x331cd4u, output, 1, '0');
        frame.at(0x331cd7u);
        output = flags.increment(output, 4, false);
        frame.at(0x331cd8u);
    }
    flags.minus(frame.read(0x331cdcu, frame.base + 12), 0, 4);
    frame.at(0x331ce0u);
    if (!flags.zf && !less()) {
        frame.at(0x331ce2u);
        frame.scratch = output;
        shift(0x331ce4u, 0x331ce9u);
        state.set(0, frame.read(0x331ce9u, decimal_point, 1), 1, 0);
        frame.store(0x331ceeu, output, 1, std::uint8_t(frame.result));
        record = frame.read(0x331cf0u, record + 4);
        frame.at(0x331cf3u);
        output = flags.increment(output, 4, false);
        frame.at(0x331cf4u);
        flags.logic(record, 4);
        frame.at(0x331cf6u);
        if (less()) {
            frame.at(0x331cf8u);
            record = flags.minus(0, record, 4);
            flags.minus(frame.read(0x331cfau, frame.base + 16, 1), 0, 1);
            frame.at(0x331cfeu);
            bool use_decimal_exponent = !flags.zf;
            if (!use_decimal_exponent) {
                flags.minus(frame.read(0x331d00u, frame.base + 12), record, 4);
                frame.at(0x331d03u);
                use_decimal_exponent = !less();
            }
            if (use_decimal_exponent) frame.store(0x331d05u, frame.base + 12, 4, record);
            frame.text = frame.read(0x331d08u, frame.base + 12);
            frame.at(0x331d0bu);
            frame.scratch = output;
            shift(0x331d0du, 0x331d12u);
            frame.at(0x331d12u);
            frame.scratch = frame.text;
            frame.at(0x331d14u);
            frame.cursor = frame.scratch;
            frame.at(0x331d16u);
            frame.scratch = flags.right(frame.scratch, 2, 4, false);
            frame.at(0x331d19u);
            frame.result = 0x30303030u;
            frame.at(0x331d1eu);
            record = output;
            write_format_padding<4>(frame, 0x331d20u, record);
            frame.at(0x331d22u);
            frame.scratch = frame.cursor;
            frame.at(0x331d24u);
            frame.scratch = flags.logic(frame.scratch & 3u, 4);
            write_format_padding<1>(frame, 0x331d27u, record);
        }
    }
    frame.result = frame.read(0x331d29u, frame.base + 8);
    record = frame.pop(0x331d2cu);
    frame.text = frame.pop(0x331d2du);
    output = frame.pop(0x331d2eu);
    frame.base = frame.pop(0x331d2fu);
    (void)frame.pop(0x331d30u);
}

struct LoadFormatDigitsSites {
    std::uint32_t buffer, push_buffer, record, push_record, input, high_word, low_word, call, ret;
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void load_format_digits(FormatterCall<State, Image> &frame, LoadFormatDigitsSites sites) {
    frame.at(sites.buffer);
    frame.result = frame.base - 40;
    frame.push(sites.push_buffer, frame.result);
    frame.at(sites.record);
    frame.result = frame.base - 16;
    frame.push(sites.push_record, frame.result);
    frame.result = frame.read(sites.input, frame.base + 8);
    frame.forward(sites.high_word, frame.result + 4);
    frame.forward(sites.low_word, frame.result);
    frame.call(sites.call, sites.ret, print_binary64_digits<Image, State>);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void print_scientific(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &record = state.gp[3];
    auto &flags = state.flags;
    const auto format_record = [&] { return frame.base - 16; };
    frame.open(0x331c2cu, 0x331c2du);
    frame.at(0x331c2fu);
    frame.stack = flags.minus(frame.stack, 40, 4);
    frame.push(0x331c32u, record);
    frame.push(0x331c33u, frame.text);
    load_format_digits<Image>(frame, {0x331c34u, 0x331c37u, 0x331c38u, 0x331c3bu,
        0x331c3cu, 0x331c3fu, 0x331c42u, 0x331c44u, 0x331c49u});
    frame.text = frame.read(0x331c49u, frame.base + 16);
    frame.at(0x331c4cu);
    frame.result = format_record();
    frame.push(0x331c4fu, frame.result);
    frame.at(0x331c50u);
    frame.result = frame.text + 1;
    frame.push(0x331c53u, frame.result);
    frame.at(0x331c54u);
    frame.result = flags.logic(0, 4);
    flags.minus(frame.read(0x331c56u, format_record()), '-', 4);
    frame.at(0x331c5au);
    state.set(0, flags.zf, 1, 0);
    frame.at(0x331c5du);
    frame.scratch = flags.logic(0, 4);
    frame.at(0x331c5fu);
    flags.logic(frame.text, 4);
    frame.at(0x331c61u);
    state.set(1, !flags.zf && flags.sf == flags.of, 1, 0);
    frame.result = flags.plus(frame.result, frame.read(0x331c64u, frame.base + 12), 4);
    frame.at(0x331c67u);
    frame.scratch = flags.plus(frame.scratch, frame.result, 4);
    frame.push(0x331c69u, frame.scratch);
    frame.call(0x331c6au, 0x331c6fu, [&](State &active) { copy_rounded_digits<Image>(active, required); });

    frame.push(0x331c6fu, 0);
    frame.forward(0x331c71u, frame.base + 20);
    frame.at(0x331c74u);
    record = format_record();
    frame.push(0x331c77u, frame.text);
    frame.forward(0x331c78u, frame.base + 12);
    frame.call(0x331c7bu, 0x331c80u, [&](State &active) { insert_scientific_punctuation<Image>(active, required); });
    frame.result = frame.read(0x331c80u, frame.base + 12);
    frame.discard_arguments(0x331c83u, 44);
    frame.text = frame.pop(0x331c86u);
    record = frame.pop(0x331c87u);
    frame.leave(0x331c88u);
    (void)frame.pop(0x331c89u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void print_fixed(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &flags = state.flags;
    const auto format_record = [&] { return frame.base - 16; };
    frame.open(0x331d31u, 0x331d32u);
    frame.at(0x331d34u);
    frame.stack = flags.minus(frame.stack, 40, 4);
    frame.push(0x331d37u, frame.text);
    load_format_digits<Image>(frame, {0x331d38u, 0x331d3bu, 0x331d3cu, 0x331d3fu,
        0x331d40u, 0x331d43u, 0x331d46u, 0x331d48u, 0x331d4du});
    frame.text = frame.read(0x331d4du, frame.base + 16);
    frame.at(0x331d50u);
    frame.result = format_record();
    frame.push(0x331d53u, frame.result);
    frame.result = frame.read(0x331d54u, format_record() + 4);
    frame.at(0x331d57u);
    frame.result = flags.plus(frame.result, frame.text, 4);
    frame.push(0x331d59u, frame.result);
    frame.at(0x331d5au);
    frame.result = flags.logic(0, 4);
    flags.minus(frame.read(0x331d5cu, format_record()), '-', 4);
    frame.at(0x331d60u);
    state.set(0, flags.zf, 1, 0);
    frame.result = flags.plus(frame.result, frame.read(0x331d63u, frame.base + 12), 4);
    frame.push(0x331d66u, frame.result);
    frame.call(0x331d67u, 0x331d6cu, [&](State &active) { copy_rounded_digits<Image>(active, required); });

    frame.push(0x331d6cu, 0);
    frame.push(0x331d6eu, frame.text);
    frame.forward(0x331d6fu, frame.base + 12);
    frame.at(0x331d72u);
    frame.result = format_record();
    frame.call(0x331d75u, 0x331d7au, [&](State &active) { insert_fixed_punctuation<Image>(active, required); });
    frame.result = frame.read(0x331d7au, frame.base + 12);
    frame.discard_arguments(0x331d7du, 40);
    frame.text = frame.pop(0x331d80u);
    frame.leave(0x331d81u);
    (void)frame.pop(0x331d82u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void print_general(State &state, Required required) {
    FormatterCall<State, Image> frame{state};
    auto &precision = state.gp[3];
    auto &destination = state.gp[7];
    auto &flags = state.flags;
    const auto format_record = [&] { return frame.base - 16; };
    const auto less = [&] { return flags.sf != flags.of; };
    frame.open(0x331d83u, 0x331d84u);
    frame.at(0x331d86u);
    frame.stack = flags.minus(frame.stack, 40, 4);
    frame.push(0x331d89u, precision);
    frame.push(0x331d8au, frame.text);
    frame.push(0x331d8bu, destination);
    load_format_digits<Image>(frame, {0x331d8cu, 0x331d8fu, 0x331d90u, 0x331d93u,
        0x331d94u, 0x331d97u, 0x331d9au, 0x331d9cu, 0x331da1u});
    frame.text = frame.read(0x331da1u, format_record() + 4);
    precision = frame.read(0x331da4u, frame.base + 16);
    frame.at(0x331da7u);
    frame.result = flags.logic(0, 4);
    frame.at(0x331da9u);
    frame.text = flags.increment(frame.text, 4, true);
    flags.minus(frame.read(0x331daau, format_record()), '-', 4);
    frame.at(0x331daeu);
    state.set(0, flags.zf, 1, 0);
    frame.result = flags.plus(frame.result, frame.read(0x331db1u, frame.base + 12), 4);
    frame.at(0x331db4u);
    destination = frame.result;
    frame.at(0x331db6u);
    frame.result = format_record();
    frame.push(0x331db9u, frame.result);
    frame.push(0x331dbau, precision);
    frame.push(0x331dbbu, destination);
    frame.call(0x331dbcu, 0x331dc1u, [&](State &active) { copy_rounded_digits<Image>(active, required); });

    frame.result = frame.read(0x331dc1u, format_record() + 4);
    frame.discard_arguments(0x331dc4u, 28);
    frame.at(0x331dc7u);
    frame.result = flags.increment(frame.result, 4, true);
    frame.at(0x331dc8u);
    flags.minus(frame.text, frame.result, 4);
    frame.at(0x331dcau);
    state.set(1, less(), 1, 0);
    frame.at(0x331dcdu);
    flags.minus(frame.result, std::uint32_t(-4), 4);
    frame.at(0x331dd0u);
    bool scientific = less();
    if (!scientific) {
        frame.at(0x331dd2u);
        flags.minus(frame.result, precision, 4);
        frame.at(0x331dd4u);
        scientific = !less();
    }
    if (scientific) {
        frame.push(0x331df7u, 1);
        frame.forward(0x331df9u, frame.base + 20);
        frame.push(0x331dfcu, precision);
        frame.forward(0x331dfdu, frame.base + 12);
        frame.at(0x331e00u);
        precision = format_record();
        frame.call(0x331e03u, 0x331e08u, [&](State &active) { insert_scientific_punctuation<Image>(active, required); });
        frame.discard_arguments(0x331e08u, 16);
    } else {
        frame.at(0x331dd6u);
        flags.logic(std::uint8_t(frame.scratch), 1);
        frame.at(0x331dd8u);
        if (!flags.zf) {
            // A rounding carry extended the whole part by one digit.
            do {
                state.set(0, frame.read(0x331ddau, destination, 1), 1, 0);
                frame.at(0x331ddcu);
                destination = flags.increment(destination, 4, false);
                frame.at(0x331dddu);
                flags.logic(std::uint8_t(frame.result), 1);
                frame.at(0x331ddfu);
            } while (!flags.zf);
            frame.store(0x331de1u, destination - 2, 1, std::uint8_t(frame.result));
        }
        frame.push(0x331de4u, 1);
        frame.push(0x331de6u, precision);
        frame.forward(0x331de7u, frame.base + 12);
        frame.at(0x331deau);
        frame.result = format_record();
        frame.call(0x331dedu, 0x331df2u, [&](State &active) { insert_fixed_punctuation<Image>(active, required); });
        frame.discard_arguments(0x331df2u, 12);
        frame.at(0x331df5u);
    }
    destination = frame.pop(0x331e0bu);
    frame.text = frame.pop(0x331e0cu);
    precision = frame.pop(0x331e0du);
    frame.leave(0x331e0eu);
    (void)frame.pop(0x331e0fu);
}

} // namespace halo2::native_tu15_crt_float
