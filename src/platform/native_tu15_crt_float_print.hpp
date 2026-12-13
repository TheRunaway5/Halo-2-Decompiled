#pragma once

#include "platform/native_tu15_crt_float_decimal.hpp"

namespace halo2::native_tu15_crt_float {

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void unpack_binary64(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &high_word = state.gp[3];
    auto &exponent = state.gp[7];
    auto &flags = state.flags;
    constexpr std::uint32_t binary64_max_exponent = 0x7ffu;
    constexpr std::uint32_t extended_max_exponent = 0x7fffu;
    constexpr std::uint32_t bias_difference = 0x3c00u;
    constexpr std::uint32_t integer_bit = 0x80000000u;
    const auto implied_bit = [&] { return frame.base - 4; };
    const auto input_then_sign = [&] { return frame.base + 12; };

    frame.open(0x3333c8u, 0x3333c9u);
    frame.push(0x3333cbu, frame.scratch);
    frame.cursor = frame.read(0x3333ccu, input_then_sign());
    frame.at(0x3333cfu);
    frame.result = flags.logic(0, 4);
    state.set(0, frame.read(0x3333d1u, frame.cursor + 6, 2), 2, 0);
    frame.push(0x3333d5u, high_word);
    frame.push(0x3333d6u, frame.text);
    frame.push(0x3333d7u, exponent);
    frame.at(0x3333d8u);
    exponent = binary64_max_exponent;
    frame.at(0x3333ddu);
    frame.text = integer_bit;
    frame.store(0x3333e2u, implied_bit(), 4, frame.text);
    frame.at(0x3333e5u);
    frame.scratch = frame.result;
    frame.at(0x3333e7u);
    frame.scratch = flags.right(frame.scratch, 4, 4, false);
    frame.at(0x3333eau);
    frame.result = flags.logic(frame.result & 0x8000u, 4);
    frame.at(0x3333efu);
    frame.scratch = flags.logic(frame.scratch & exponent, 4);
    frame.store(0x3333f1u, input_then_sign(), 4, frame.result);
    frame.result = frame.read(0x3333f4u, frame.cursor + 4);
    frame.cursor = frame.read(0x3333f7u, frame.cursor);
    frame.at(0x3333f9u);
    high_word = std::uint16_t(frame.scratch);
    frame.at(0x3333fcu);
    frame.result = flags.logic(frame.result & 0xfffffu, 4);
    frame.at(0x333401u);
    flags.logic(high_word, 4);
    frame.at(0x333403u);

    bool zero = false;
    if (flags.zf) {
        frame.at(0x333418u);
        high_word = flags.logic(0, 4);
        frame.at(0x33341au);
        flags.minus(frame.result, high_word, 4);
        frame.at(0x33341cu);
        if (flags.zf) {
            frame.at(0x33341eu);
            flags.minus(frame.cursor, high_word, 4);
            frame.at(0x333420u);
            zero = flags.zf;
        }
        if (zero) {
            frame.result = frame.read(0x333422u, frame.base + 8);
            frame.store(0x333425u, frame.result + 4, 4, high_word);
            frame.store(0x333428u, frame.result, 4, high_word);
            frame.store(0x33342au, frame.result + 8, 2, std::uint16_t(high_word));
            frame.at(0x33342eu);
        } else {
            frame.at(0x333430u);
            exponent = frame.scratch + bias_difference + 1;
            frame.store(0x333436u, implied_bit(), 4, high_word);
        }
    } else {
        frame.at(0x333405u);
        flags.minus(high_word, exponent, 4);
        frame.at(0x333407u);
        if (flags.zf) {
            frame.at(0x333411u);
            exponent = extended_max_exponent;
            frame.at(0x333416u);
        } else {
            frame.at(0x333409u);
            exponent = frame.scratch + bias_difference;
            frame.at(0x33340fu);
        }
    }

    if (!zero) {
        frame.at(0x333439u);
        frame.scratch = frame.cursor;
        frame.at(0x33343bu);
        frame.scratch = flags.right(frame.scratch, 21, 4, false);
        frame.at(0x33343eu);
        frame.result = flags.shift(frame.result, 11, 4);
        frame.at(0x333441u);
        frame.scratch = flags.logic(frame.scratch | frame.result, 4);
        frame.scratch = flags.logic(frame.scratch | frame.read(0x333443u, implied_bit()), 4);
        frame.result = frame.read(0x333446u, frame.base + 8);
        frame.at(0x333449u);
        frame.cursor = flags.shift(frame.cursor, 11, 4);
        frame.at(0x33344cu);
        flags.logic(frame.text & frame.scratch, 4);
        frame.store(0x33344eu, frame.result + 4, 4, frame.scratch);
        frame.store(0x333451u, frame.result, 4, frame.cursor);
        frame.at(0x333453u);

        // Bring a binary64 subnormal into the explicit-integer-bit format.
        while (flags.zf) {
            frame.scratch = frame.read(0x333455u, frame.result);
            frame.cursor = frame.read(0x333457u, frame.result + 4);
            frame.at(0x33345au);
            high_word = frame.scratch;
            frame.at(0x33345cu);
            frame.cursor = flags.shift(frame.cursor, 1, 4);
            frame.at(0x33345eu);
            high_word = flags.right(high_word, 31, 4, false);
            frame.at(0x333461u);
            frame.cursor = flags.logic(frame.cursor | high_word, 4);
            frame.at(0x333463u);
            frame.scratch = flags.plus(frame.scratch, frame.scratch, 4);
            frame.at(0x333465u);
            exponent = flags.plus(exponent, 0xffffu, 4);
            frame.at(0x33346bu);
            flags.logic(frame.text & frame.cursor, 4);
            frame.store(0x33346du, frame.result + 4, 4, frame.cursor);
            frame.store(0x333470u, frame.result, 4, frame.scratch);
            frame.at(0x333472u);
        }
        frame.scratch = frame.read(0x333474u, input_then_sign());
        frame.at(0x333477u);
        frame.scratch = flags.logic(frame.scratch | exponent, 4);
        frame.store(0x333479u, frame.result + 8, 2, std::uint16_t(frame.scratch));
    }
    exponent = frame.pop(0x33347du);
    frame.text = frame.pop(0x33347eu);
    high_word = frame.pop(0x33347fu);
    frame.leave(0x333480u);
    (void)frame.pop(0x333481u);
}

template<SourcePhysicsContactImage Image, class State>
struct DecimalDigitOutput {
    FormatterCall<State, Image> frame;
    std::uint32_t &output = frame.state.gp[3];
    std::uint32_t &precision = frame.state.gp[7];

    enum class Local : std::uint32_t {
        previous = -44u, tenth = -32u, significand = -20u, exponent = -10u,
        remaining = -8u, status = -4u, input_low = 8u, input_high = 12u,
        exponent_then_cursor = 16u, requested_digits = 20u, fixed_format = 24u, record = 28u,
    };
    static constexpr std::uint32_t max_biased_exponent = 0x7fffu;
    static constexpr std::uint32_t significand_top = 0x80000000u;
    static constexpr std::uint32_t quiet_nan_bit = 0x40000000u;
    static constexpr std::uint32_t max_precision = 21;

    auto &flags() const { return frame.state.flags; }
    auto address(Local local) const { return frame.base + std::uint32_t(local); }
    bool less() const { return flags().sf != flags().of; }
    bool greater() const { return !flags().zf && !less(); }
    auto digits() const { return output + 4; }

    void initialize() {
        frame.open(0x333b30u, 0x333b31u);
        frame.at(0x333b33u);
        frame.stack = flags().minus(frame.stack, 44, 4);
        frame.result = frame.read(0x333b36u, address(Local::exponent_then_cursor));
        frame.push(0x333b39u, output);
        output = frame.read(0x333b3au, address(Local::record));
        frame.push(0x333b3du, frame.text);
        frame.at(0x333b3eu);
        frame.scratch = frame.result;
        frame.at(0x333b40u);
        frame.text = max_biased_exponent;
        frame.at(0x333b45u);
        frame.scratch = flags().logic(frame.scratch & 0x8000u, 4);
        frame.at(0x333b4bu);
        frame.result = flags().logic(frame.result & frame.text, 4);
        frame.at(0x333b4du);
        flags().logic(std::uint16_t(frame.scratch), 2);
        frame.push(0x333b50u, precision);

        // Writable extended representation of 0.1 for the final adjustment.
        constexpr std::uint32_t tenth_sites[]{
            0x333b51u, 0x333b55u, 0x333b59u, 0x333b5du, 0x333b61u, 0x333b65u,
            0x333b69u, 0x333b6du, 0x333b71u, 0x333b75u, 0x333b79u, 0x333b7du,
        };
        constexpr std::uint8_t tenth_bytes[]{
            0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xfb, 0x3f,
        };
        for (unsigned i = 0; i < std::size(tenth_sites); ++i) {
            frame.store(tenth_sites[i], address(Local::tenth) + i, 1, tenth_bytes[i]);
        }
        frame.store(0x333b81u, address(Local::status), 4, 1);
        frame.at(0x333b88u);
        frame.cursor = frame.result;
        frame.at(0x333b8au);
        if (flags().zf) {
            frame.store(0x333b92u, output + 2, 1, ' ');
        } else {
            frame.store(0x333b8cu, output + 2, 1, '-');
            frame.at(0x333b90u);
        }
    }

    bool is_zero() {
        frame.at(0x333b96u);
        flags().logic(std::uint16_t(frame.cursor), 2);
        precision = frame.read(0x333b99u, address(Local::input_high));
        frame.at(0x333b9cu);
        if (!flags().zf) return false;
        frame.at(0x333b9eu);
        flags().logic(precision, 4);
        frame.at(0x333ba0u);
        if (!flags().zf) return false;
        flags().minus(frame.read(0x333ba2u, address(Local::input_low)), precision, 4);
        frame.at(0x333ba5u);
        return flags().zf;
    }

    void finish_nonfinite(bool short_token) {
        if (short_token) {
            frame.at(0x333bfcu);
            precision = digits();
            copy_word_and_advance(frame, 0x333bffu, frame.text, precision);
            copy_word_and_advance<2>(frame, 0x333c00u, frame.text, precision);
            frame.store(0x333c02u, output + 3, 1, 5);
        } else {
            frame.at(0x333c14u);
            precision = digits();
            copy_word_and_advance(frame, 0x333c17u, frame.text, precision);
            copy_word_and_advance<2>(frame, 0x333c18u, frame.text, precision);
            copy_word_and_advance<1>(frame, 0x333c1au, frame.text, precision);
            frame.store(0x333c1bu, output + 3, 1, 6);
            frame.at(0x333c1fu);
        }
        frame.modify(0x333c06u, address(Local::status), 4, [&](auto) { return flags().logic(0, 4); });
        frame.at(0x333c0au);
    }

    void nonfinite() {
        frame.at(0x333bb0u);
        frame.result = significand_top;
        frame.at(0x333bb5u);
        flags().minus(precision, frame.result, 4);
        frame.store(0x333bb7u, output, 2, 1);
        frame.at(0x333bbcu);
        bool infinity = flags().zf;
        if (infinity) {
            flags().minus(frame.read(0x333bbeu, address(Local::input_low)), 0, 4);
            frame.at(0x333bc2u);
            infinity = flags().zf;
        }
        if (!infinity) {
            frame.at(0x333bc4u);
            flags().logic(precision & quiet_nan_bit, 4);
            frame.at(0x333bcau);
            if (flags().zf) {
                frame.at(0x333bccu);
                frame.text = native_crt_image::Addresses<Image>::data(0x4206c4u, 0x41cc54u);
                frame.at(0x333bd1u);
                finish_nonfinite(false);
                return;
            }
        }

        frame.at(0x333bd3u);
        flags().logic(std::uint16_t(frame.scratch), 2);
        frame.at(0x333bd6u);
        if (!flags().zf) {
            frame.at(0x333bd8u);
            flags().minus(precision, significand_top | quiet_nan_bit, 4);
            frame.at(0x333bdeu);
            if (flags().zf) {
                flags().minus(frame.read(0x333be0u, address(Local::input_low)), 0, 4);
                frame.at(0x333be4u);
                if (flags().zf) {
                    frame.at(0x333be6u);
                    frame.text = native_crt_image::Addresses<Image>::data(0x4206bcu, 0x41cc4cu);
                    frame.at(0x333bebu);
                    finish_nonfinite(true);
                    return;
                }
                frame.at(0x333c0fu);
                frame.text = native_crt_image::Addresses<Image>::data(0x4206acu, 0x41cc3cu);
                finish_nonfinite(false);
                return;
            }
        }

        frame.at(0x333bedu);
        flags().minus(precision, frame.result, 4);
        frame.at(0x333befu);
        if (flags().zf) {
            flags().minus(frame.read(0x333bf1u, address(Local::input_low)), 0, 4);
            frame.at(0x333bf5u);
            if (flags().zf) {
                frame.at(0x333bf7u);
                frame.text = native_crt_image::Addresses<Image>::data(0x4206b4u, 0x41cc44u);
                finish_nonfinite(true);
                return;
            }
        }
        frame.at(0x333c0fu);
        frame.text = native_crt_image::Addresses<Image>::data(0x4206acu, 0x41cc3cu);
        finish_nonfinite(false);
    }

    void scale_for_digits() {
        frame.at(0x333c21u);
        frame.result = std::uint16_t(frame.cursor);
        frame.at(0x333c24u);
        frame.text = frame.result;
        // Use the original fixed-point approximation for the decimal exponent.
        frame.at(0x333c26u);
        frame.result = flags().product(frame.result, 0x4d10u);
        frame.modify(0x333c2cu, address(Local::significand), 2,
            [&](auto) { return flags().logic(0, 2); });
        frame.at(0x333c31u);
        frame.scratch = precision;
        frame.at(0x333c33u);
        frame.scratch = flags().right(frame.scratch, 24, 4, false);
        frame.at(0x333c36u);
        frame.text = flags().right(frame.text, 8, 4, false);
        frame.at(0x333c39u);
        frame.scratch = frame.text + frame.scratch * 2u;
        frame.at(0x333c3cu);
        frame.scratch = flags().product(frame.scratch, 0x4du);
        frame.at(0x333c3fu);
        frame.text = frame.scratch + frame.result - 0x134312f4u;
        frame.result = frame.read(0x333c46u, address(Local::input_low));
        frame.store(0x333c49u, address(Local::significand) + 2, 4, frame.result);
        frame.at(0x333c4cu);
        frame.text = flags().right(frame.text, 16, 4, true);
        frame.at(0x333c4fu);
        frame.result = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(frame.text)));
        frame.at(0x333c52u);
        frame.result = flags().minus(0, frame.result, 4);
        frame.push(0x333c54u, 1);
        frame.push(0x333c56u, frame.result);
        frame.at(0x333c57u);
        frame.result = address(Local::significand);
        frame.push(0x333c5au, frame.result);
        frame.store(0x333c5bu, address(Local::exponent), 2, std::uint16_t(frame.cursor));
        frame.store(0x333c5fu, address(Local::significand) + 6, 4, precision);
        frame.call(0x333c62u, 0x333c67u, scale_power_of_ten<Image, State>);
        frame.discard_arguments(0x333c67u, 12);
        flags().minus(frame.read(0x333c6au, address(Local::exponent), 2), 0x3fffu, 2);
        frame.at(0x333c70u);
        if (!flags().cf) {
            frame.at(0x333c72u);
            frame.result = address(Local::tenth);
            frame.push(0x333c75u, frame.result);
            frame.at(0x333c76u);
            frame.result = address(Local::significand);
            frame.push(0x333c79u, frame.result);
            frame.at(0x333c7au);
            frame.text = flags().increment(frame.text, 4, false);
            frame.call(0x333c7bu, 0x333c80u, multiply_extended<Image, State>);
            frame.scratch = frame.pop(0x333c80u);
            frame.scratch = frame.pop(0x333c81u);
        }
    }

    bool choose_precision() {
        flags().logic(frame.read(0x333c82u, address(Local::fixed_format), 1) & 1u, 1);
        precision = frame.read(0x333c86u, address(Local::requested_digits));
        frame.store(0x333c89u, output, 2, std::uint16_t(frame.text));
        frame.at(0x333c8cu);
        if (!flags().zf) {
            frame.at(0x333c8eu);
            frame.result = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(frame.text)));
            frame.at(0x333c91u);
            precision = flags().plus(precision, frame.result, 4);
            frame.at(0x333c93u);
            flags().logic(precision, 4);
            frame.at(0x333c95u);
            if (!greater()) return false;
        }
        frame.at(0x333ca0u);
        flags().minus(precision, max_precision, 4);
        frame.at(0x333ca3u);
        if (greater()) {
            frame.push(0x333ca5u, max_precision);
            precision = frame.pop(0x333ca7u);
        }
        return true;
    }

    void align_significand() {
        frame.text = frame.read(0x333ca8u, address(Local::exponent), 2);
        frame.at(0x333cacu);
        frame.text = flags().minus(frame.text, 0x3ffeu, 4);
        frame.modify(0x333cb2u, address(Local::exponent), 2, [&](auto) { return flags().logic(0, 2); });
        frame.store(0x333cb7u, address(Local::exponent_then_cursor), 4, 8);
        do {
            frame.at(0x333cbeu);
            frame.result = address(Local::significand);
            frame.push(0x333cc1u, frame.result);
            frame.call(0x333cc2u, 0x333cc7u, shift_significand_left<Image, State>);
            frame.modify(0x333cc7u, address(Local::exponent_then_cursor), 4,
                [&](auto value) { return flags().increment(value, 4, true); });
            frame.scratch = frame.pop(0x333ccau);
            frame.at(0x333ccbu);
        } while (!flags().zf);
        frame.at(0x333ccdu);
        flags().logic(frame.text, 4);
        frame.at(0x333ccfu);
        if (!less()) return;

        frame.at(0x333cd1u);
        frame.text = flags().minus(0, frame.text, 4);
        frame.at(0x333cd3u);
        frame.text = flags().logic(frame.text & 0xffu, 4);
        frame.at(0x333cd9u);
        if (!greater()) return;
        do {
            frame.at(0x333cdbu);
            frame.result = address(Local::significand);
            frame.push(0x333cdeu, frame.result);
            frame.call(0x333cdfu, 0x333ce4u, shift_significand_right<Image, State>);
            frame.at(0x333ce4u);
            frame.text = flags().increment(frame.text, 4, true);
            frame.scratch = frame.pop(0x333ce5u);
            frame.at(0x333ce6u);
        } while (!flags().zf);
    }

    void extract_digits() {
        frame.at(0x333ce8u);
        frame.scratch = precision + 1;
        frame.at(0x333cebu);
        flags().logic(frame.scratch, 4);
        frame.at(0x333cedu);
        frame.result = digits();
        frame.store(0x333cf0u, address(Local::exponent_then_cursor), 4, frame.result);
        frame.at(0x333cf3u);
        if (!greater()) return;
        frame.store(0x333cf5u, address(Local::remaining), 4, frame.scratch);

        // Extract one digit from each tenfold significand and keep a guard digit.
        do {
            frame.at(0x333cf8u);
            frame.text = address(Local::significand);
            frame.at(0x333cfbu);
            precision = address(Local::previous);
            copy_word_and_advance(frame, 0x333cfeu, frame.text, precision);
            copy_word_and_advance(frame, 0x333cffu, frame.text, precision);
            frame.at(0x333d00u);
            frame.result = address(Local::significand);
            frame.push(0x333d03u, frame.result);
            copy_word_and_advance(frame, 0x333d04u, frame.text, precision);
            frame.call(0x333d05u, 0x333d0au, shift_significand_left<Image, State>);
            frame.at(0x333d0au);
            frame.result = address(Local::significand);
            frame.push(0x333d0du, frame.result);
            frame.call(0x333d0eu, 0x333d13u, shift_significand_left<Image, State>);
            frame.at(0x333d13u);
            frame.result = address(Local::previous);
            frame.push(0x333d16u, frame.result);
            frame.at(0x333d17u);
            frame.result = address(Local::significand);
            frame.push(0x333d1au, frame.result);
            frame.call(0x333d1bu, 0x333d20u, add_significands<Image, State>);
            frame.at(0x333d20u);
            frame.result = address(Local::significand);
            frame.push(0x333d23u, frame.result);
            frame.call(0x333d24u, 0x333d29u, shift_significand_left<Image, State>);
            frame.state.set(0, frame.read(0x333d29u, address(Local::exponent) + 1, 1), 1, 0);
            frame.scratch = frame.read(0x333d2cu, address(Local::exponent_then_cursor));
            frame.at(0x333d2fu);
            frame.state.set(0, flags().plus(std::uint8_t(frame.result), '0', 1), 1, 0);
            frame.discard_arguments(0x333d31u, 20);
            frame.modify(0x333d34u, address(Local::exponent_then_cursor), 4,
                [&](auto value) { return flags().increment(value, 4, false); });
            frame.modify(0x333d37u, address(Local::remaining), 4,
                [&](auto value) { return flags().increment(value, 4, true); });
            frame.store(0x333d3au, frame.scratch, 1, std::uint8_t(frame.result));
            frame.store(0x333d3cu, address(Local::exponent) + 1, 1, 0);
            frame.at(0x333d40u);
        } while (!flags().zf);
        frame.result = frame.read(0x333d42u, address(Local::exponent_then_cursor));
    }

    bool round_digits() {
        frame.at(0x333d45u);
        frame.result = flags().increment(frame.result, 4, true);
        frame.state.set(1, frame.read(0x333d46u, frame.result, 1), 1, 0);
        frame.at(0x333d48u);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x333d49u);
        flags().minus(std::uint8_t(frame.scratch), '5', 1);
        frame.at(0x333d4cu);
        frame.scratch = digits();
        frame.at(0x333d4fu);

        if (less()) {
            for (;;) {
                frame.at(0x333d87u);
                flags().minus(frame.result, frame.scratch, 4);
                frame.at(0x333d89u);
                if (flags().cf) break;
                flags().minus(frame.read(0x333d81u, frame.result, 1), '0', 1);
                frame.at(0x333d84u);
                if (!flags().zf) break;
                frame.at(0x333d86u);
                frame.result = flags().increment(frame.result, 4, true);
            }
            frame.at(0x333d8bu);
            flags().minus(frame.result, frame.scratch, 4);
            frame.at(0x333d8du);
            if (flags().cf) {
                frame.store(0x333d8fu, frame.scratch, 1, '0');
                return false;
            }
        } else {
            frame.at(0x333d51u);
            for (;;) {
                frame.at(0x333d5cu);
                flags().minus(frame.result, frame.scratch, 4);
                frame.at(0x333d5eu);
                if (flags().cf) break;
                flags().minus(frame.read(0x333d53u, frame.result, 1), '9', 1);
                frame.at(0x333d56u);
                if (!flags().zf) break;
                frame.store(0x333d58u, frame.result, 1, '0');
                frame.at(0x333d5bu);
                frame.result = flags().increment(frame.result, 4, true);
            }
            frame.at(0x333d60u);
            flags().minus(frame.result, frame.scratch, 4);
            frame.at(0x333d62u);
            if (flags().cf) {
                frame.at(0x333d64u);
                frame.result = flags().increment(frame.result, 4, false);
                frame.modify(0x333d65u, output, 2,
                    [&](auto value) { return flags().increment(value, 2, false); });
            }
            frame.modify(0x333d68u, frame.result, 1,
                [&](auto value) { return flags().increment(value, 1, false); });
        }

        frame.at(0x333d6au);
        frame.state.set(0, flags().minus(std::uint8_t(frame.result), std::uint8_t(output), 1), 1, 0);
        frame.at(0x333d6cu);
        frame.state.set(0, flags().minus(std::uint8_t(frame.result), 3, 1), 1, 0);
        frame.store(0x333d6eu, output + 3, 1, std::uint8_t(frame.result));
        frame.at(0x333d71u);
        frame.result = std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(frame.result)));
        frame.store(0x333d74u, digits() + frame.result, 1, 0);
        return true;
    }

    bool finite_digits() {
        scale_for_digits();
        if (!choose_precision()) return zero_with_digit();
        align_significand();
        extract_digits();
        if (!round_digits()) {
            zero_result();
            return false;
        }
        return true;
    }

    bool zero_with_digit() {
        frame.store(0x333c97u, digits(), 1, '0');
        frame.at(0x333c9bu);
        zero_result();
        return false;
    }

    void zero_result() {
        frame.modify(0x333d92u, output, 2, [&](auto) { return flags().logic(0, 2); });
        frame.at(0x333d96u);
        frame.result = flags().logic(0, 4);
        frame.store(0x333d98u, output + 2, 1, ' ');
        frame.store(0x333d9cu, output + 3, 1, 1);
        frame.store(0x333da0u, output + 5, 1, 0);
        frame.at(0x333da4u);
        frame.result = flags().increment(frame.result, 4, false);
        frame.at(0x333da5u);
    }

    void print() {
        initialize();
        bool use_saved_status;
        if (is_zero()) {
            use_saved_status = zero_with_digit();
        } else {
            frame.at(0x333babu);
            flags().minus(std::uint16_t(frame.cursor), std::uint16_t(frame.text), 2);
            frame.at(0x333baeu);
            if (flags().zf) {
                nonfinite();
                use_saved_status = true;
            } else {
                use_saved_status = finite_digits();
            }
        }
        if (use_saved_status) frame.result = frame.read(0x333d79u, address(Local::status));
        precision = frame.pop(0x333d7cu);
        frame.text = frame.pop(0x333d7du);
        output = frame.pop(0x333d7eu);
        frame.leave(0x333d7fu);
        (void)frame.pop(0x333d80u);
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void print_extended_digits(State &state) {
    DecimalDigitOutput<Image, State> output{{state}};
    output.print();
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void print_binary64_digits(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &destination = state.gp[7];
    auto &flags = state.flags;
    constexpr std::uint32_t extended_size = 12;
    const auto extended = [&] { return frame.base - extended_size; };
    const auto digit_record = [&] { return frame.base - 40; };

    frame.open(0x333482u, 0x333483u);
    frame.at(0x333485u);
    frame.stack = flags.minus(frame.stack, 40, 4);
    frame.push(0x333488u, frame.text);
    frame.push(0x333489u, destination);
    frame.at(0x33348au);
    frame.result = frame.base + 8;
    frame.push(0x33348du, frame.result);
    frame.at(0x33348eu);
    frame.result = extended();
    frame.push(0x333491u, frame.result);
    frame.call(0x333492u, 0x333497u, unpack_binary64<Image, State>);
    frame.scratch = frame.pop(0x333497u);
    frame.scratch = frame.pop(0x333498u);
    frame.at(0x333499u);
    frame.result = digit_record();
    frame.push(0x33349cu, frame.result);
    frame.push(0x33349du, 0);
    frame.push(0x33349fu, 17);
    frame.at(0x3334a1u);
    frame.stack = flags.minus(frame.stack, extended_size, 4);
    frame.at(0x3334a4u);
    frame.text = extended();
    frame.at(0x3334a7u);
    destination = frame.stack;
    copy_word_and_advance(frame, 0x3334a9u, frame.text, destination);
    copy_word_and_advance(frame, 0x3334aau, frame.text, destination);
    copy_word_and_advance<2>(frame, 0x3334abu, frame.text, destination);
    frame.call(0x3334adu, 0x3334b2u, print_extended_digits<Image, State>);

    frame.scratch = frame.read(0x3334b2u, frame.base + 16);
    destination = frame.read(0x3334b5u, frame.base + 20);
    frame.store(0x3334b8u, frame.scratch + 8, 4, frame.result);
    frame.result = std::uint32_t(std::bit_cast<std::int8_t>(
        std::uint8_t(frame.read(0x3334bbu, digit_record() + 2, 1))));
    frame.store(0x3334bfu, frame.scratch, 4, frame.result);
    frame.result = std::uint32_t(std::bit_cast<std::int16_t>(
        std::uint16_t(frame.read(0x3334c1u, digit_record(), 2))));
    frame.store(0x3334c5u, frame.scratch + 4, 4, frame.result);
    frame.at(0x3334c8u);
    frame.result = digit_record() + 4;
    frame.at(0x3334cbu);
    frame.text = destination;
    frame.at(0x3334cdu);
    frame.cursor = frame.result;
    frame.discard_arguments(0x3334cfu, 24);
    frame.at(0x3334d2u);
    frame.text = flags.minus(frame.text, frame.cursor, 4);
    do {
        state.set(2, frame.read(0x3334d4u, frame.result, 1), 1, 0);
        frame.store(0x3334d6u, frame.text + frame.result, 1, std::uint8_t(frame.cursor));
        frame.at(0x3334d9u);
        frame.result = flags.increment(frame.result, 4, false);
        frame.at(0x3334dau);
        flags.logic(std::uint8_t(frame.cursor), 1);
        frame.at(0x3334dcu);
    } while (!flags.zf);
    frame.store(0x3334deu, frame.scratch + 12, 4, destination);
    destination = frame.pop(0x3334e1u);
    frame.at(0x3334e2u);
    frame.result = frame.scratch;
    frame.text = frame.pop(0x3334e4u);
    frame.leave(0x3334e5u);
    (void)frame.pop(0x3334e6u);
}

} // namespace halo2::native_tu15_crt_float
