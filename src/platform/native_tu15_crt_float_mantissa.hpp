#pragma once

#include "platform/native_tu15_crt_float_formatters.hpp"

namespace halo2::native_tu15_crt_float {

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void add_word_with_carry(State &state) {
    FormatterCall<State, Image> frame{state};
    frame.cursor = frame.read(0x3336f0u, frame.stack + 4);
    frame.push(0x3336f4u, frame.text);
    frame.text = frame.read(0x3336f5u, frame.stack + 12);
    frame.at(0x3336f9u);
    frame.scratch = frame.cursor + frame.text;
    frame.at(0x3336fcu);
    frame.result = state.flags.logic(0, 4);
    frame.at(0x3336feu);
    state.flags.minus(frame.scratch, frame.cursor, 4);
    frame.at(0x333700u);
    if (!state.flags.cf) {
        frame.at(0x333702u);
        state.flags.minus(frame.scratch, frame.text, 4);
        frame.at(0x333704u);
    }
    if (state.flags.cf) {
        frame.at(0x333706u);
        frame.result = state.flags.logic(0, 4);
        frame.at(0x333708u);
        frame.result = state.flags.increment(frame.result, 4, false);
    }
    frame.cursor = frame.read(0x333709u, frame.stack + 16);
    frame.store(0x33370du, frame.cursor, 4, frame.scratch);
    frame.text = frame.pop(0x33370fu);
    (void)frame.pop(0x333710u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void copy_mantissa(State &state) {
    FormatterCall<State, Image> frame{state};
    frame.result = frame.read(0x332bf8u, frame.stack + 8);
    frame.scratch = frame.read(0x332bfcu, frame.stack + 4);
    frame.push(0x332c00u, 3);
    frame.cursor = frame.pop(0x332c02u);
    frame.at(0x332c03u);
    frame.scratch = state.flags.minus(frame.scratch, frame.result, 4);
    frame.push(0x332c05u, frame.text);
    do {
        frame.text = frame.read(0x332c06u, frame.result);
        frame.store(0x332c08u, frame.scratch + frame.result, 4, frame.text);
        frame.at(0x332c0bu);
        frame.result = state.flags.plus(frame.result, 4, 4);
        frame.at(0x332c0eu);
        frame.cursor = state.flags.increment(frame.cursor, 4, true);
        frame.at(0x332c0fu);
    } while (!state.flags.zf);
    frame.text = frame.pop(0x332c11u);
    (void)frame.pop(0x332c12u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void mantissa_is_zero(State &state) {
    FormatterCall<State, Image> frame{state};
    frame.at(0x332c13u);
    frame.result = state.flags.logic(0, 4);
    for (;;) {
        frame.scratch = frame.read(0x332c15u, frame.stack + 4);
        state.flags.minus(frame.read(0x332c19u, frame.scratch + frame.result * 4u), 0, 4);
        frame.at(0x332c1du);
        if (!state.flags.zf) {
            frame.at(0x332c29u);
            frame.result = state.flags.logic(0, 4);
            (void)frame.pop(0x332c2bu);
            return;
        }
        frame.at(0x332c1fu);
        frame.result = state.flags.increment(frame.result, 4, false);
        frame.at(0x332c20u);
        state.flags.minus(frame.result, 3, 4);
        frame.at(0x332c23u);
        if (state.flags.sf == state.flags.of) break;
    }
    frame.at(0x332c25u);
    frame.result = state.flags.logic(0, 4);
    frame.at(0x332c27u);
    frame.result = state.flags.increment(frame.result, 4, false);
    (void)frame.pop(0x332c28u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void discarded_bits_are_zero(State &state) {
    FormatterCall<State, Image> frame{state};
    frame.result = frame.read(0x332b07u, frame.stack + 8);
    frame.push(0x332b0bu, 32);
    frame.scratch = frame.pop(0x332b0du);
    frame.at(0x332b0eu);
    frame.cursor = (frame.result & 0x80000000u) ? 0xffffffffu : 0;
    frame.at(0x332b0fu);
    state.quotient(frame.scratch, true);
    frame.push(0x332b11u, 31);
    frame.scratch = frame.pop(0x332b13u);
    frame.at(0x332b14u);
    frame.scratch = state.flags.minus(frame.scratch, frame.cursor, 4);
    frame.at(0x332b16u);
    frame.cursor = state.flags.logic(0xffffffffu, 4);
    frame.at(0x332b19u);
    frame.cursor = state.flags.shift(frame.cursor, std::uint8_t(frame.scratch), 4);
    frame.scratch = frame.read(0x332b1bu, frame.stack + 4);
    frame.at(0x332b1fu);
    frame.cursor = ~frame.cursor;
    state.flags.logic(frame.read(0x332b21u, frame.scratch + frame.result * 4u) & frame.cursor, 4);
    frame.at(0x332b24u);

    while (state.flags.zf) {
        frame.at(0x332b2fu);
        frame.result = state.flags.increment(frame.result, 4, false);
        frame.at(0x332b30u);
        state.flags.minus(frame.result, 3, 4);
        frame.at(0x332b33u);
        if (state.flags.sf == state.flags.of) {
            frame.at(0x332b35u);
            frame.result = state.flags.logic(0, 4);
            frame.at(0x332b37u);
            frame.result = state.flags.increment(frame.result, 4, false);
            (void)frame.pop(0x332b38u);
            return;
        }
        state.flags.minus(frame.read(0x332b29u, frame.scratch + frame.result * 4u), 0, 4);
        frame.at(0x332b2du);
    }
    frame.at(0x332b26u);
    frame.result = state.flags.logic(0, 4);
    (void)frame.pop(0x332b28u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void increment_mantissa_bit(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &word_address = state.gp[7];
    frame.result = frame.read(0x332b39u, frame.stack + 8);
    frame.push(0x332b3du, frame.text);
    frame.push(0x332b3eu, word_address);
    frame.push(0x332b3fu, 32);
    frame.scratch = frame.pop(0x332b41u);
    frame.at(0x332b42u);
    frame.cursor = (frame.result & 0x80000000u) ? 0xffffffffu : 0;
    frame.at(0x332b43u);
    state.quotient(frame.scratch, true);
    word_address = frame.read(0x332b45u, frame.stack + 12);
    frame.at(0x332b49u);
    frame.text = frame.result;
    frame.at(0x332b4bu);
    frame.result = word_address + frame.text * 4u;
    frame.push(0x332b4eu, frame.result);
    frame.push(0x332b4fu, 31);
    frame.scratch = frame.pop(0x332b51u);
    frame.at(0x332b52u);
    frame.scratch = state.flags.minus(frame.scratch, frame.cursor, 4);
    frame.at(0x332b54u);
    frame.cursor = state.flags.logic(0, 4);
    frame.at(0x332b56u);
    frame.cursor = state.flags.increment(frame.cursor, 4, false);
    frame.at(0x332b57u);
    frame.cursor = state.flags.shift(frame.cursor, std::uint8_t(frame.scratch), 4);
    frame.push(0x332b59u, frame.cursor);
    frame.forward(0x332b5au, frame.result);
    frame.call(0x332b5cu, 0x332b61u, add_word_with_carry<Image, State>);
    frame.discard_arguments(0x332b61u, 12);
    frame.at(0x332b64u);
    frame.text = state.flags.increment(frame.text, 4, true);
    frame.at(0x332b65u);
    if (!state.flags.sf) {
        frame.at(0x332b67u);
        word_address += frame.text * 4u;
        do {
            frame.at(0x332b6au);
            state.flags.logic(frame.result, 4);
            frame.at(0x332b6cu);
            if (state.flags.zf) break;
            frame.push(0x332b6eu, word_address);
            frame.push(0x332b6fu, 1);
            frame.forward(0x332b71u, word_address);
            frame.call(0x332b73u, 0x332b78u, add_word_with_carry<Image, State>);
            frame.discard_arguments(0x332b78u, 12);
            frame.at(0x332b7bu);
            frame.text = state.flags.increment(frame.text, 4, true);
            frame.at(0x332b7cu);
            word_address = state.flags.minus(word_address, 4, 4);
            frame.at(0x332b7fu);
            state.flags.logic(frame.text, 4);
            frame.at(0x332b81u);
        } while (state.flags.sf == state.flags.of);
    }
    word_address = frame.pop(0x332b83u);
    frame.text = frame.pop(0x332b84u);
    (void)frame.pop(0x332b85u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void round_mantissa(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &word_index = state.gp[3];
    auto &position = state.gp[7];
    frame.open(0x332b86u, 0x332b87u);
    frame.push(0x332b89u, frame.scratch);
    frame.modify(0x332b8au, frame.base - 4, 4, [&](auto) { return state.flags.logic(0, 4); });
    frame.push(0x332b8eu, word_index);
    frame.push(0x332b8fu, frame.text);
    frame.push(0x332b90u, position);
    position = frame.read(0x332b91u, frame.base + 12);
    frame.at(0x332b94u);
    position = state.flags.increment(position, 4, true);
    frame.push(0x332b95u, 32);
    frame.at(0x332b97u);
    frame.result = position + 1;
    frame.scratch = frame.pop(0x332b9au);
    frame.at(0x332b9bu);
    frame.cursor = (frame.result & 0x80000000u) ? 0xffffffffu : 0;
    frame.at(0x332b9cu);
    state.quotient(frame.scratch, true);
    frame.push(0x332b9eu, 31);
    frame.text = frame.pop(0x332ba0u);
    frame.at(0x332ba1u);
    frame.text = state.flags.minus(frame.text, frame.cursor, 4);
    frame.at(0x332ba3u);
    frame.cursor = state.flags.logic(0, 4);
    frame.at(0x332ba5u);
    frame.cursor = state.flags.increment(frame.cursor, 4, false);
    frame.at(0x332ba6u);
    frame.scratch = frame.text;
    frame.at(0x332ba8u);
    frame.cursor = state.flags.shift(frame.cursor, std::uint8_t(frame.scratch), 4);
    frame.at(0x332baau);
    word_index = frame.result;
    frame.result = frame.read(0x332bacu, frame.base + 8);
    state.flags.logic(frame.read(0x332bafu, frame.result + word_index * 4u) & frame.cursor, 4);
    frame.at(0x332bb2u);

    if (!state.flags.zf) {
        frame.at(0x332bb4u);
        frame.scratch = position + 1;
        frame.push(0x332bb7u, frame.scratch);
        frame.push(0x332bb8u, frame.result);
        frame.call(0x332bb9u, 0x332bbeu, discarded_bits_are_zero<Image, State>);
        frame.at(0x332bbeu);
        state.flags.logic(frame.result, 4);
        frame.scratch = frame.pop(0x332bc0u);
        frame.scratch = frame.pop(0x332bc1u);
        frame.at(0x332bc2u);
        if (state.flags.zf) {
            frame.push(0x332bc4u, position);
            frame.forward(0x332bc5u, frame.base + 8);
            frame.call(0x332bc8u, 0x332bcdu, increment_mantissa_bit<Image, State>);
            frame.scratch = frame.pop(0x332bcdu);
            frame.scratch = frame.pop(0x332bceu);
            frame.store(0x332bcfu, frame.base - 4, 4, frame.result);
        }
        frame.result = frame.read(0x332bd2u, frame.base + 8);
    }

    // Drop the discarded words and clear low bits in the final retained word.
    frame.at(0x332bd5u);
    frame.cursor = state.flags.logic(0xffffffffu, 4);
    frame.at(0x332bd8u);
    frame.scratch = frame.text;
    frame.at(0x332bdau);
    frame.cursor = state.flags.shift(frame.cursor, std::uint8_t(frame.scratch), 4);
    frame.push(0x332bdcu, 3);
    frame.scratch = frame.pop(0x332bdeu);
    frame.modify(0x332bdfu, frame.result + word_index * 4u, 4,
        [&](auto word) { return state.flags.logic(word & frame.cursor, 4); });
    frame.at(0x332be2u);
    word_index = state.flags.increment(word_index, 4, false);
    frame.at(0x332be3u);
    state.flags.minus(word_index, frame.scratch, 4);
    frame.at(0x332be5u);
    if (state.flags.sf != state.flags.of) {
        frame.at(0x332be7u);
        position = frame.result + word_index * 4u;
        frame.at(0x332beau);
        frame.scratch = state.flags.minus(frame.scratch, word_index, 4);
        frame.at(0x332becu);
        frame.result = state.flags.logic(0, 4);
        constexpr std::uint32_t fill_site = 0x332beeu;
        frame.at(fill_site);
        while (frame.scratch) {
            physics_step_detail::w(state.memory, state.observe, frame.pc(fill_site), position, 4, frame.result);
            position += (state.other_flags & 0x400u) ? std::uint32_t(-4) : 4u;
            --frame.scratch;
            frame.at(fill_site);
        }
    }
    frame.result = frame.read(0x332bf0u, frame.base - 4);
    position = frame.pop(0x332bf3u);
    frame.text = frame.pop(0x332bf4u);
    word_index = frame.pop(0x332bf5u);
    frame.leave(0x332bf6u);
    (void)frame.pop(0x332bf7u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void shift_mantissa_right(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &mantissa = state.gp[3];
    auto &low_mask = state.gp[7];
    frame.open(0x332c2cu, 0x332c2du);
    frame.at(0x332c2fu);
    frame.stack = state.flags.minus(frame.stack, 12, 4);
    frame.result = frame.read(0x332c32u, frame.base + 12);
    frame.push(0x332c35u, mantissa);
    frame.push(0x332c36u, frame.text);
    frame.push(0x332c37u, low_mask);
    frame.push(0x332c38u, 32);
    frame.text = frame.pop(0x332c3au);
    frame.at(0x332c3bu);
    frame.cursor = (frame.result & 0x80000000u) ? 0xffffffffu : 0;
    frame.at(0x332c3cu);
    frame.scratch = frame.text;
    frame.at(0x332c3eu);
    state.quotient(frame.scratch, true);
    mantissa = frame.read(0x332c40u, frame.base + 8);
    frame.at(0x332c43u);
    low_mask = state.flags.logic(0xffffffffu, 4);
    frame.store(0x332c46u, frame.base + 12, 4, frame.text);
    frame.at(0x332c49u);
    frame.scratch = frame.cursor;
    frame.at(0x332c4bu);
    low_mask = state.flags.shift(low_mask, std::uint8_t(frame.scratch), 4);
    frame.store(0x332c4du, frame.base - 8, 4, frame.result);
    frame.at(0x332c50u);
    frame.result = state.flags.logic(0, 4);
    frame.modify(0x332c52u, frame.base + 12, 4,
        [&](auto width) { return state.flags.minus(width, frame.cursor, 4); });
    frame.at(0x332c55u);
    low_mask = ~low_mask;
    frame.store(0x332c57u, frame.base - 4, 4, frame.result);

    // Shift each word by the residual bit count, carrying its low bits into
    // the following word. Apply the whole-word displacement in a second pass.
    do {
        frame.text = frame.read(0x332c5au, mantissa + frame.result * 4u);
        frame.at(0x332c5du);
        frame.scratch = frame.text;
        frame.at(0x332c5fu);
        frame.scratch = state.flags.logic(frame.scratch & low_mask, 4);
        frame.store(0x332c61u, frame.base - 12, 4, frame.scratch);
        frame.at(0x332c64u);
        frame.scratch = frame.cursor;
        frame.at(0x332c66u);
        frame.text = state.flags.right(frame.text, std::uint8_t(frame.scratch), 4, false);
        frame.scratch = frame.read(0x332c68u, frame.base + 12);
        frame.text = state.flags.logic(frame.text | frame.read(0x332c6bu, frame.base - 4), 4);
        frame.store(0x332c6eu, mantissa + frame.result * 4u, 4, frame.text);
        frame.text = frame.read(0x332c71u, frame.base - 12);
        frame.at(0x332c74u);
        frame.text = state.flags.shift(frame.text, std::uint8_t(frame.scratch), 4);
        frame.at(0x332c76u);
        frame.result = state.flags.increment(frame.result, 4, false);
        frame.at(0x332c77u);
        state.flags.minus(frame.result, 3, 4);
        frame.store(0x332c7au, frame.base - 4, 4, frame.text);
        frame.at(0x332c7du);
    } while (state.flags.sf != state.flags.of);
    frame.push(0x332c7fu, 2);
    frame.result = frame.pop(0x332c81u);
    frame.at(0x332c82u);
    frame.scratch = frame.result;
    frame.scratch = state.flags.minus(frame.scratch, frame.read(0x332c84u, frame.base - 8), 4);
    frame.at(0x332c87u);
    frame.scratch = mantissa + frame.scratch * 4u;
    do {
        state.flags.minus(frame.result, frame.read(0x332c8au, frame.base - 8), 4);
        frame.at(0x332c8du);
        if (state.flags.sf == state.flags.of) {
            frame.cursor = frame.read(0x332c8fu, frame.scratch);
            frame.store(0x332c91u, mantissa + frame.result * 4u, 4, frame.cursor);
            frame.at(0x332c94u);
        } else {
            frame.modify(0x332c96u, mantissa + frame.result * 4u, 4, [&](auto) { return state.flags.logic(0, 4); });
        }
        frame.at(0x332c9au);
        frame.result = state.flags.increment(frame.result, 4, true);
        frame.at(0x332c9bu);
        frame.scratch = state.flags.minus(frame.scratch, 4, 4);
        frame.at(0x332c9eu);
        state.flags.logic(frame.result, 4);
        frame.at(0x332ca0u);
    } while (state.flags.sf == state.flags.of);
    low_mask = frame.pop(0x332ca2u);
    frame.text = frame.pop(0x332ca3u);
    mantissa = frame.pop(0x332ca4u);
    frame.leave(0x332ca5u);
    (void)frame.pop(0x332ca6u);
}

// Fields in the retained binary32 and binary64 format records.
enum class BinaryFormatField : std::uint32_t {
    exponent_limit = 0, minimum_exponent = 4, precision = 8,
    exponent_width = 12, output_width = 16, exponent_bias = 20,
};

template<SourcePhysicsContactImage Image, class State>
struct BinaryFloatEncoding {
    FormatterCall<State, Image> frame;
    auto &flags() const { return frame.state.flags; }

    std::uint32_t mantissa() const { return frame.base - 12; }
    std::uint32_t backup() const { return frame.base - 24; }
    std::uint32_t format(BinaryFormatField field) const {
        return frame.text + static_cast<std::uint32_t>(field);
    }

    std::uint32_t &biased_exponent = frame.state.gp[3];
    std::uint32_t &exponent = frame.state.gp[7];

    bool load_extended() {
        frame.open(0x332ca7u, 0x332ca8u);
        frame.at(0x332caau);
        frame.stack = flags().minus(frame.stack, 24, 4);
        frame.result = frame.read(0x332cadu, frame.base + 8);
        frame.scratch = frame.read(0x332cb0u, frame.result + 10, 2);
        frame.push(0x332cb4u, biased_exponent);
        frame.push(0x332cb5u, frame.text);
        frame.text = frame.read(0x332cb6u, frame.base + 16);
        frame.push(0x332cb9u, exponent);
        frame.at(0x332cbau);
        exponent = frame.scratch;
        frame.at(0x332cbcu);
        frame.scratch = flags().logic(frame.scratch & 0x8000u, 4);
        frame.store(0x332cc2u, frame.base + 8, 4, frame.scratch);
        frame.scratch = frame.read(0x332cc5u, frame.result + 6);
        frame.store(0x332cc8u, mantissa(), 4, frame.scratch);
        frame.scratch = frame.read(0x332ccbu, frame.result + 2);
        frame.result = frame.read(0x332cceu, frame.result, 2);
        frame.at(0x332cd1u);
        frame.result = flags().shift(frame.result, 16, 4);
        frame.at(0x332cd4u);
        exponent = flags().logic(exponent & 0x7fffu, 4);
        frame.at(0x332cdau);
        exponent = flags().minus(exponent, 0x3fffu, 4);
        frame.at(0x332ce0u);
        flags().minus(exponent, std::uint32_t(-16383), 4);
        frame.store(0x332ce6u, mantissa() + 8, 4, frame.result);
        frame.at(0x332ce9u);
        frame.result = mantissa();
        frame.store(0x332cecu, mantissa() + 4, 4, frame.scratch);
        frame.push(0x332cefu, frame.result);
        frame.at(0x332cf0u);
        return flags().zf;
    }

    void zero_words(const std::array<std::uint32_t, 3> &sites) {
        for (const auto site : sites) {
            frame.store(site, exponent, 4, frame.result);
            exponent += (frame.state.other_flags & 0x400u) ? std::uint32_t(-4) : 4u;
        }
    }

    void return_tiny() {
        frame.push(0x332d08u, 2);
        frame.result = frame.pop(0x332d0au);
        frame.at(0x332d0bu);
    }

    void encode_zero_exponent() {
        frame.at(0x332cf2u);
        biased_exponent = flags().logic(0, 4);
        frame.call(0x332cf4u, 0x332cf9u, mantissa_is_zero<Image, State>);
        frame.at(0x332cf9u);
        flags().logic(frame.result, 4);
        frame.scratch = frame.pop(0x332cfbu);
        frame.at(0x332cfcu);
        if (flags().zf) {
            frame.at(0x332d02u);
            exponent = mantissa();
            zero_words({0x332d05u, 0x332d06u, 0x332d07u});
            return_tiny();
        } else {
            frame.at(0x332dbfu);
            frame.result = flags().logic(0, 4);
        }
    }

    void encode_tiny() {
        frame.at(0x332d39u);
        frame.result = flags().logic(0, 4);
        frame.at(0x332d3bu);
        exponent = mantissa();
        zero_words({0x332d3eu, 0x332d3fu, 0x332d40u});
        frame.at(0x332d41u);
        finish_underflow();
    }

    void finish_underflow() {
        frame.at(0x332d7fu);
        biased_exponent = flags().logic(0, 4);
        frame.at(0x332d81u);
        return_tiny();
    }

    void encode_subnormal() {
        // Restore the unrounded significand and align it at the minimum
        // representable exponent before rounding at the destination precision.
        frame.at(0x332d47u);
        frame.result = flags().minus(frame.result, exponent, 4);
        frame.at(0x332d49u);
        exponent = frame.result;
        frame.at(0x332d4bu);
        frame.result = backup();
        frame.push(0x332d4eu, frame.result);
        frame.at(0x332d4fu);
        frame.result = mantissa();
        frame.push(0x332d52u, frame.result);
        frame.call(0x332d53u, 0x332d58u, copy_mantissa<Image, State>);
        frame.at(0x332d58u);
        frame.result = mantissa();
        frame.push(0x332d5bu, exponent);
        frame.push(0x332d5cu, frame.result);
        frame.call(0x332d5du, 0x332d62u, shift_mantissa_right<Image, State>);
        frame.forward(0x332d62u, format(BinaryFormatField::precision));
        frame.at(0x332d65u);
        frame.result = mantissa();
        frame.push(0x332d68u, frame.result);
        frame.call(0x332d69u, 0x332d6eu, round_mantissa<Image, State>);
        frame.result = frame.read(0x332d6eu, format(BinaryFormatField::exponent_width));
        frame.at(0x332d71u);
        frame.result = flags().increment(frame.result, 4, false);
        frame.push(0x332d72u, frame.result);
        frame.at(0x332d73u);
        frame.result = mantissa();
        frame.push(0x332d76u, frame.result);
        frame.call(0x332d77u, 0x332d7cu, shift_mantissa_right<Image, State>);
        frame.discard_arguments(0x332d7cu, 32);
        finish_underflow();
    }

    void encode_overflow() {
        frame.at(0x332d8au);
        frame.result = flags().logic(0, 4);
        frame.at(0x332d8cu);
        exponent = mantissa();
        zero_words({0x332d8fu, 0x332d90u, 0x332d91u});
        frame.modify(0x332d92u, mantissa() + 3, 1, [&](auto byte) {
            return flags().logic(byte | 0x80u, 1);
        });
        frame.at(0x332d96u);
        frame.result = mantissa();
        frame.push(0x332d99u, frame.result);
        frame.call(0x332d9au, 0x332d9fu, shift_mantissa_right<Image, State>);
        biased_exponent = frame.read(0x332d9fu, format(BinaryFormatField::exponent_bias));
        biased_exponent = flags().plus(biased_exponent, frame.read(0x332da2u, format(BinaryFormatField::exponent_limit)), 4);
        frame.scratch = frame.pop(0x332da4u);
        frame.at(0x332da5u);
        frame.result = flags().logic(0, 4);
        frame.scratch = frame.pop(0x332da7u);
        frame.at(0x332da8u);
        frame.result = flags().increment(frame.result, 4, false);
        frame.at(0x332da9u);
    }

    void encode_normal() {
        biased_exponent = frame.read(0x332dabu, format(BinaryFormatField::exponent_bias));
        frame.modify(0x332daeu, mantissa() + 3, 1, [&](auto byte) {
            return flags().logic(byte & 0x7fu, 1);
        });
        frame.at(0x332db2u);
        frame.result = mantissa();
        frame.push(0x332db5u, frame.result);
        frame.at(0x332db6u);
        biased_exponent = flags().plus(biased_exponent, exponent, 4);
        frame.call(0x332db8u, 0x332dbdu, shift_mantissa_right<Image, State>);
        frame.scratch = frame.pop(0x332dbdu);
        frame.scratch = frame.pop(0x332dbeu);
        frame.at(0x332dbfu);
        frame.result = flags().logic(0, 4);
    }

    void classify_and_encode() {
        frame.at(0x332d10u);
        frame.result = backup();
        frame.push(0x332d13u, frame.result);
        frame.call(0x332d14u, 0x332d19u, copy_mantissa<Image, State>);
        frame.forward(0x332d19u, format(BinaryFormatField::precision));
        frame.at(0x332d1cu);
        frame.result = mantissa();
        frame.push(0x332d1fu, frame.result);
        frame.call(0x332d20u, 0x332d25u, round_mantissa<Image, State>);
        frame.discard_arguments(0x332d25u, 16);
        frame.at(0x332d28u);
        flags().logic(frame.result, 4);
        frame.at(0x332d2au);
        if (!flags().zf) {
            frame.at(0x332d2cu);
            exponent = flags().increment(exponent, 4, false);
        }
        frame.result = frame.read(0x332d2du, format(BinaryFormatField::minimum_exponent));
        frame.at(0x332d30u);
        frame.scratch = frame.result;
        frame.scratch = flags().minus(frame.scratch, frame.read(0x332d32u, format(BinaryFormatField::precision)), 4);
        frame.at(0x332d35u);
        flags().minus(exponent, frame.scratch, 4);
        frame.at(0x332d37u);
        if (flags().sf != flags().of) {
            encode_tiny();
            return;
        }
        frame.at(0x332d43u);
        flags().minus(exponent, frame.result, 4);
        frame.at(0x332d45u);
        if (flags().zf || flags().sf != flags().of) {
            encode_subnormal();
            return;
        }
        flags().minus(exponent, frame.read(0x332d83u, format(BinaryFormatField::exponent_limit)), 4);
        frame.forward(0x332d85u, format(BinaryFormatField::exponent_width));
        frame.at(0x332d88u);
        if (flags().sf == flags().of) encode_overflow();
        else encode_normal();
    }

    void pack_result() {
        frame.push(0x332dc1u, 31);
        frame.scratch = frame.pop(0x332dc3u);
        frame.scratch = flags().minus(frame.scratch, frame.read(0x332dc4u, format(BinaryFormatField::exponent_width)), 4);
        frame.text = frame.read(0x332dc7u, format(BinaryFormatField::output_width));
        frame.at(0x332dcau);
        biased_exponent = flags().shift(biased_exponent, std::uint8_t(frame.scratch), 4);
        frame.scratch = frame.read(0x332dccu, frame.base + 8);
        frame.at(0x332dcfu);
        frame.scratch = flags().minus(0, frame.scratch, 4);
        frame.at(0x332dd1u);
        frame.scratch = flags().borrow(frame.scratch, frame.scratch, 4);
        frame.at(0x332dd3u);
        frame.scratch = flags().logic(frame.scratch & 0x80000000u, 4);
        frame.at(0x332dd9u);
        biased_exponent = flags().logic(biased_exponent | frame.scratch, 4);
        biased_exponent = flags().logic(biased_exponent | frame.read(0x332ddbu, mantissa()), 4);
        frame.at(0x332ddeu);
        flags().minus(frame.text, 64, 4);
        frame.at(0x332de1u);
        if (flags().zf) {
            frame.scratch = frame.read(0x332de3u, frame.base + 12);
            frame.cursor = frame.read(0x332de6u, mantissa() + 4);
            frame.store(0x332de9u, frame.scratch + 4, 4, biased_exponent);
            frame.store(0x332decu, frame.scratch, 4, frame.cursor);
            frame.at(0x332deeu);
        } else {
            frame.at(0x332df0u);
            flags().minus(frame.text, 32, 4);
            frame.at(0x332df3u);
            if (flags().zf) {
                frame.scratch = frame.read(0x332df5u, frame.base + 12);
                frame.store(0x332df8u, frame.scratch, 4, biased_exponent);
            }
        }
        exponent = frame.pop(0x332dfau);
        frame.text = frame.pop(0x332dfbu);
        biased_exponent = frame.pop(0x332dfcu);
        frame.leave(0x332dfdu);
        (void)frame.pop(0x332dfeu);
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void encode_binary_float(State &state) {
    BinaryFloatEncoding<Image, State> conversion{{state}};
    if (conversion.load_extended()) conversion.encode_zero_exponent();
    else conversion.classify_and_encode();
    conversion.pack_result();
}

} // namespace halo2::native_tu15_crt_float
