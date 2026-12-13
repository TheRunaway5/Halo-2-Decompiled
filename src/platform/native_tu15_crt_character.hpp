#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "platform/native_tu15_crt_float_formatters.hpp"

namespace halo2::native_tu15_crt_character {

constexpr std::uint32_t classification_table = 0x46e8e0u;
constexpr std::uint32_t multibyte_width = 0x46e8e8u;
constexpr std::uint32_t uppercase_mask = 1;

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void classify(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(classification_table, 0x469820u);
    native_tu15_crt_float::FormatterCall<State> frame{state};
    frame.result = frame.read(pc(0x32f05cu), frame.stack + 4);
    frame.at(pc(0x32f060u));
    frame.scratch = frame.result + 1;
    frame.at(pc(0x32f063u));
    state.flags.minus(frame.scratch, 256, 4);
    frame.at(pc(0x32f069u));
    // The table includes an EOF entry at index -1.
    if (state.flags.cf || state.flags.zf) {
        frame.scratch = frame.read(pc(0x32f06bu), table);
        frame.result = frame.read(pc(0x32f071u), frame.scratch + frame.result * 2u, 2);
        frame.result = state.flags.logic(frame.result & frame.read(pc(0x32f075u), frame.stack + 8), 4);
        (void)frame.pop(pc(0x32f079u));
    } else {
        frame.at(pc(0x32f07au));
        frame.result = state.flags.logic(0, 4);
        (void)frame.pop(pc(0x32f07cu));
    }
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void lowercase(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(classification_table, 0x469820u);
    constexpr auto mb_width = Address::data(multibyte_width, 0x469828u);
    native_tu15_crt_float::FormatterCall<State> frame{state};
    auto &flags = state.flags;
    flags.minus(frame.read(pc(0x32b98du), mb_width), 1, 4);
    frame.push(pc(0x32b994u), frame.text);
    frame.text = frame.read(pc(0x32b995u), frame.stack + 8);
    frame.at(pc(0x32b999u));
    if (flags.zf || flags.sf != flags.of) {
        frame.result = frame.read(pc(0x32b9a7u), table);
        frame.result = frame.read(pc(0x32b9acu), frame.result + frame.text * 2u, 1);
        frame.at(pc(0x32b9b0u));
        frame.result = flags.logic(frame.result & uppercase_mask, 4);
    } else {
        frame.push(pc(0x32b99bu), uppercase_mask);
        frame.push(pc(0x32b99du), frame.text);
        frame.call(pc(0x32b99eu), pc(0x32b9a3u), classify<Image, State>);
        frame.scratch = frame.pop(pc(0x32b9a3u));
        frame.scratch = frame.pop(pc(0x32b9a4u));
        frame.at(pc(0x32b9a5u));
    }

    frame.at(pc(0x32b9b3u));
    flags.logic(frame.result, 4);
    frame.at(pc(0x32b9b5u));
    frame.result = frame.text + ('a' - 'A');
    frame.at(pc(0x32b9b8u));
    if (flags.zf) {
        frame.at(pc(0x32b9bau));
        frame.result = frame.text;
    }
    frame.text = frame.pop(pc(0x32b9bcu));
    (void)frame.pop(pc(0x32b9bdu));
}

} // namespace halo2::native_tu15_crt_character
