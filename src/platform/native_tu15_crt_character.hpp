#pragma once

#include "platform/native_tu15_crt_float_formatters.hpp"

namespace halo2::native_tu15_crt_character {

constexpr std::uint32_t classification_table = 0x46e8e0u;
constexpr std::uint32_t multibyte_width = 0x46e8e8u;
constexpr std::uint32_t uppercase_mask = 1;

template<class State>
void classify(State &state) {
    native_tu15_crt_float::FormatterCall<State> frame{state};
    frame.result = frame.read(0x32f05cu, frame.stack + 4);
    frame.at(0x32f060u);
    frame.scratch = frame.result + 1;
    frame.at(0x32f063u);
    state.flags.minus(frame.scratch, 256, 4);
    frame.at(0x32f069u);
    // The table includes an EOF entry at index -1.
    if (state.flags.cf || state.flags.zf) {
        frame.scratch = frame.read(0x32f06bu, classification_table);
        frame.result = frame.read(0x32f071u, frame.scratch + frame.result * 2u, 2);
        frame.result = state.flags.logic(frame.result & frame.read(0x32f075u, frame.stack + 8), 4);
        (void)frame.pop(0x32f079u);
    } else {
        frame.at(0x32f07au);
        frame.result = state.flags.logic(0, 4);
        (void)frame.pop(0x32f07cu);
    }
}

template<class State>
void lowercase(State &state) {
    native_tu15_crt_float::FormatterCall<State> frame{state};
    auto &flags = state.flags;
    flags.minus(frame.read(0x32b98du, multibyte_width), 1, 4);
    frame.push(0x32b994u, frame.text);
    frame.text = frame.read(0x32b995u, frame.stack + 8);
    frame.at(0x32b999u);
    if (flags.zf || flags.sf != flags.of) {
        frame.result = frame.read(0x32b9a7u, classification_table);
        frame.result = frame.read(0x32b9acu, frame.result + frame.text * 2u, 1);
        frame.at(0x32b9b0u);
        frame.result = flags.logic(frame.result & uppercase_mask, 4);
    } else {
        frame.push(0x32b99bu, uppercase_mask);
        frame.push(0x32b99du, frame.text);
        frame.call(0x32b99eu, 0x32b9a3u, classify<State>);
        frame.scratch = frame.pop(0x32b9a3u);
        frame.scratch = frame.pop(0x32b9a4u);
        frame.at(0x32b9a5u);
    }

    frame.at(0x32b9b3u);
    flags.logic(frame.result, 4);
    frame.at(0x32b9b5u);
    frame.result = frame.text + ('a' - 'A');
    frame.at(0x32b9b8u);
    if (flags.zf) {
        frame.at(0x32b9bau);
        frame.result = frame.text;
    }
    frame.text = frame.pop(0x32b9bcu);
    (void)frame.pop(0x32b9bdu);
}

} // namespace halo2::native_tu15_crt_character
