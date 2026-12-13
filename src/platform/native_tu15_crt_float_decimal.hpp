#pragma once

#include "platform/native_tu15_crt_float_mantissa.hpp"

namespace halo2::native_tu15_crt_float {

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void add_significands(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &right = state.gp[7];
    frame.push(0x333711u, frame.text);
    frame.text = frame.read(0x333712u, frame.stack + 8);
    frame.push(0x333716u, right);
    right = frame.read(0x333717u, frame.stack + 16);

    frame.push(0x33371bu, frame.text);
    frame.forward(0x33371cu, right);
    frame.forward(0x33371eu, frame.text);
    frame.call(0x333720u, 0x333725u, add_word_with_carry<Image, State>);
    frame.discard_arguments(0x333725u, 12);
    frame.at(0x333728u);
    state.flags.logic(frame.result, 4);
    frame.at(0x33372au);
    if (!state.flags.zf) {
        frame.at(0x33372cu);
        frame.result = frame.text + 4;
        frame.push(0x33372fu, frame.result);
        frame.push(0x333730u, 1);
        frame.forward(0x333732u, frame.result);
        frame.call(0x333734u, 0x333739u, add_word_with_carry<Image, State>);
        frame.discard_arguments(0x333739u, 12);
        frame.at(0x33373cu);
        state.flags.logic(frame.result, 4);
        frame.at(0x33373eu);
        if (!state.flags.zf) {
            frame.modify(0x333740u, frame.text + 8, 4,
                [&](auto word) { return state.flags.increment(word, 4, false); });
        }
    }

    frame.at(0x333743u);
    frame.result = frame.text + 4;
    frame.push(0x333746u, frame.result);
    frame.forward(0x333747u, right + 4);
    frame.forward(0x33374au, frame.result);
    frame.call(0x33374cu, 0x333751u, add_word_with_carry<Image, State>);
    frame.discard_arguments(0x333751u, 12);
    frame.at(0x333754u);
    state.flags.logic(frame.result, 4);
    frame.at(0x333756u);
    if (!state.flags.zf) {
        frame.modify(0x333758u, frame.text + 8, 4,
            [&](auto word) { return state.flags.increment(word, 4, false); });
    }
    frame.at(0x33375bu);
    frame.result = frame.text + 8;
    frame.push(0x33375eu, frame.result);
    frame.forward(0x33375fu, right + 8);
    frame.forward(0x333762u, frame.result);
    frame.call(0x333764u, 0x333769u, add_word_with_carry<Image, State>);
    frame.discard_arguments(0x333769u, 12);
    right = frame.pop(0x33376cu);
    frame.text = frame.pop(0x33376du);
    (void)frame.pop(0x33376eu);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void shift_significand_left(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &middle = state.gp[7];
    frame.result = frame.read(0x33376fu, frame.stack + 4);
    frame.push(0x333773u, frame.text);
    frame.text = frame.read(0x333774u, frame.result);
    frame.at(0x333776u);
    frame.scratch = frame.text;
    frame.at(0x333778u);
    frame.text = state.flags.plus(frame.text, frame.text, 4);
    frame.push(0x33377au, middle);
    middle = frame.read(0x33377bu, frame.result + 4);
    frame.at(0x33377eu);
    frame.scratch = state.flags.right(frame.scratch, 31, 4, false);
    frame.store(0x333781u, frame.result, 4, frame.text);
    frame.at(0x333783u);
    frame.text = middle * 2u;
    frame.at(0x333786u);
    frame.text = state.flags.logic(frame.text | frame.scratch, 4);
    frame.scratch = frame.read(0x333788u, frame.result + 8);
    frame.at(0x33378bu);
    frame.cursor = middle;
    frame.at(0x33378du);
    frame.cursor = state.flags.right(frame.cursor, 31, 4, false);
    frame.at(0x333790u);
    frame.scratch = state.flags.shift(frame.scratch, 1, 4);
    frame.at(0x333792u);
    frame.scratch = state.flags.logic(frame.scratch | frame.cursor, 4);
    middle = frame.pop(0x333794u);
    frame.store(0x333795u, frame.result + 4, 4, frame.text);
    frame.store(0x333798u, frame.result + 8, 4, frame.scratch);
    frame.text = frame.pop(0x33379bu);
    (void)frame.pop(0x33379cu);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void shift_significand_right(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &middle = state.gp[7];
    frame.result = frame.read(0x33379du, frame.stack + 4);
    frame.cursor = frame.read(0x3337a1u, frame.result + 8);
    frame.scratch = frame.read(0x3337a4u, frame.result + 4);
    frame.push(0x3337a7u, frame.text);
    frame.push(0x3337a8u, middle);
    frame.at(0x3337a9u);
    middle = frame.scratch;
    frame.at(0x3337abu);
    frame.text = frame.cursor;
    frame.at(0x3337adu);
    frame.scratch = state.flags.right(frame.scratch, 1, 4, false);
    frame.at(0x3337afu);
    frame.text = state.flags.shift(frame.text, 31, 4);
    frame.at(0x3337b2u);
    frame.scratch = state.flags.logic(frame.scratch | frame.text, 4);
    frame.store(0x3337b4u, frame.result + 4, 4, frame.scratch);
    frame.scratch = frame.read(0x3337b7u, frame.result);
    frame.at(0x3337b9u);
    middle = state.flags.shift(middle, 31, 4);
    frame.at(0x3337bcu);
    frame.scratch = state.flags.right(frame.scratch, 1, 4, false);
    frame.at(0x3337beu);
    frame.scratch = state.flags.logic(frame.scratch | middle, 4);
    frame.at(0x3337c0u);
    frame.cursor = state.flags.right(frame.cursor, 1, 4, false);
    middle = frame.pop(0x3337c2u);
    frame.store(0x3337c3u, frame.result + 8, 4, frame.cursor);
    frame.store(0x3337c6u, frame.result, 4, frame.scratch);
    frame.text = frame.pop(0x3337c8u);
    (void)frame.pop(0x3337c9u);
}

template<unsigned Width = 4, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void copy_word_and_advance(const FormatterCall<State, Image> &frame, std::uint32_t site,
                           std::uint32_t &source, std::uint32_t &destination) {
    const auto word = frame.read(site, source, Width);
    physics_step_detail::w(frame.state.memory, frame.state.observe, frame.pc(site), destination, Width, word);
    const auto step = (frame.state.other_flags & 0x400u) ? std::uint32_t(-Width) : Width;
    source += step;
    destination += step;
}

template<SourcePhysicsContactImage Image, class State>
struct DecimalSignificand {
    FormatterCall<State, Image> frame;
    std::uint32_t &significand = frame.state.gp[3];
    std::uint32_t &destination = frame.state.gp[7];
    auto &flags() const { return frame.state.flags; }

    void accumulate_digits() {
        frame.store(0x3337eeu, frame.base + 16, 4, frame.result);
        do {
            // Multiply the prior significand by ten using (4x + x) * 2.
            frame.at(0x3337f1u);
            frame.text = significand;
            frame.at(0x3337f3u);
            destination = frame.base - 16;
            copy_word_and_advance(frame, 0x3337f6u, frame.text, destination);
            copy_word_and_advance(frame, 0x3337f7u, frame.text, destination);
            frame.push(0x3337f8u, significand);
            copy_word_and_advance(frame, 0x3337f9u, frame.text, destination);
            frame.call(0x3337fau, 0x3337ffu, shift_significand_left<Image, State>);
            frame.push(0x3337ffu, significand);
            frame.call(0x333800u, 0x333805u, shift_significand_left<Image, State>);
            frame.at(0x333805u);
            frame.result = frame.base - 16;
            frame.push(0x333808u, frame.result);
            frame.push(0x333809u, significand);
            frame.call(0x33380au, 0x33380fu, add_significands<Image, State>);
            frame.push(0x33380fu, significand);
            frame.call(0x333810u, 0x333815u, shift_significand_left<Image, State>);

            frame.result = frame.read(0x333815u, frame.base + 8);
            const auto digit = std::uint8_t(frame.read(0x333818u, frame.result, 1));
            frame.result = std::uint32_t(std::bit_cast<std::int8_t>(digit));
            frame.modify(0x33381bu, frame.base - 12, 4, [&](auto) { return flags().logic(0, 4); });
            frame.modify(0x33381fu, frame.base - 8, 4, [&](auto) { return flags().logic(0, 4); });
            frame.store(0x333823u, frame.base - 16, 4, frame.result);
            frame.at(0x333826u);
            frame.result = frame.base - 16;
            frame.push(0x333829u, frame.result);
            frame.push(0x33382au, significand);
            frame.call(0x33382bu, 0x333830u, add_significands<Image, State>);
            frame.discard_arguments(0x333830u, 28);
            frame.modify(0x333833u, frame.base + 8, 4, [&](auto address) {
                return flags().increment(address, 4, false);
            });
            frame.modify(0x333836u, frame.base + 16, 4, [&](auto count) {
                return flags().increment(count, 4, true);
            });
            frame.at(0x333839u);
        } while (!flags().zf);
        frame.at(0x33383bu);
        frame.cursor = flags().logic(0, 4);
    }

    void normalize() {
        flags().minus(frame.read(0x33383du, significand + 8), frame.cursor, 4);
        frame.at(0x333840u);
        if (flags().zf) {
            destination = frame.read(0x333842u, significand + 8);
            do {
                frame.scratch = frame.read(0x333845u, significand + 4);
                frame.modify(0x333848u, frame.base - 4, 4, [&](auto exponent) {
                    return flags().plus(exponent, 0xfff0u, 4);
                });
                frame.at(0x33384fu);
                frame.result = frame.scratch;
                frame.at(0x333851u);
                frame.result = flags().right(frame.result, 16, 4, false);
                frame.at(0x333854u);
                destination = frame.result;
                frame.result = frame.read(0x333856u, significand);
                frame.at(0x333858u);
                frame.text = frame.result;
                frame.at(0x33385au);
                frame.text = flags().right(frame.text, 16, 4, false);
                frame.at(0x33385du);
                frame.scratch = flags().shift(frame.scratch, 16, 4);
                frame.at(0x333860u);
                frame.text = flags().logic(frame.text | frame.scratch, 4);
                frame.at(0x333862u);
                frame.result = flags().shift(frame.result, 16, 4);
                frame.at(0x333865u);
                flags().minus(destination, frame.cursor, 4);
                frame.store(0x333867u, significand + 4, 4, frame.text);
                frame.store(0x33386au, significand, 4, frame.result);
                frame.at(0x33386cu);
            } while (flags().zf);
            frame.store(0x33386eu, significand + 8, 4, destination);
        }
        frame.at(0x333871u);
        frame.text = 0x8000u;
        frame.at(0x333876u);
        for (;;) {
            flags().logic(frame.read(0x333886u, significand + 8) & frame.text, 4);
            frame.at(0x333889u);
            if (!flags().zf) break;
            frame.push(0x333878u, significand);
            frame.call(0x333879u, 0x33387eu, shift_significand_left<Image, State>);
            frame.modify(0x33387eu, frame.base - 4, 4, [&](auto exponent) {
                return flags().plus(exponent, 0xffffu, 4);
            });
            frame.scratch = frame.pop(0x333885u);
        }
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void digits_to_extended(State &state) {
    DecimalSignificand<Image, State> conversion{{state}};
    auto &frame = conversion.frame;
    auto &flags = state.flags;
    auto &significand = conversion.significand;
    frame.open(0x3337cau, 0x3337cbu);
    frame.at(0x3337cdu);
    frame.stack = flags.minus(frame.stack, 16, 4);
    frame.result = frame.read(0x3337d0u, frame.base + 12);
    frame.push(0x3337d3u, significand);
    significand = frame.read(0x3337d4u, frame.base + 16);
    frame.at(0x3337d7u);
    frame.cursor = flags.logic(0, 4);
    frame.at(0x3337d9u);
    flags.minus(frame.result, frame.cursor, 4);
    frame.push(0x3337dbu, frame.text);
    frame.push(0x3337dcu, conversion.destination);
    frame.store(0x3337ddu, frame.base - 4, 4, 0x404eu);
    frame.store(0x3337e4u, significand, 4, frame.cursor);
    frame.store(0x3337e6u, significand + 4, 4, frame.cursor);
    frame.store(0x3337e9u, significand + 8, 4, frame.cursor);
    frame.at(0x3337ecu);
    if (!flags.cf && !flags.zf) conversion.accumulate_digits();
    conversion.normalize();
    state.set(0, frame.read(0x33388bu, frame.base - 4, 2), 2, 0);
    conversion.destination = frame.pop(0x33388fu);
    frame.text = frame.pop(0x333890u);
    frame.store(0x333891u, significand + 10, 2, std::uint16_t(frame.result));
    significand = frame.pop(0x333895u);
    frame.leave(0x333896u);
    (void)frame.pop(0x333897u);
}

template<SourcePhysicsContactImage Image, class State>
struct ExtendedProduct {
    FormatterCall<State, Image> frame;
    std::uint32_t &right = frame.state.gp[3];
    std::uint32_t &sign = frame.state.gp[7];
    auto &flags() const { return frame.state.flags; }

    std::uint32_t accumulator() const { return frame.base - 36; }
    std::uint32_t exponent_sum() const { return frame.base + 8; }
    std::uint32_t lost_bits() const { return frame.base - 20; }

    enum class Input { finite, shared_zero, left_zero, saturated };

    Input load_operands() {
        auto &state = frame.state;
        frame.open(0x333898u, 0x333899u);
        frame.at(0x33389bu);
        frame.stack = flags().minus(frame.stack, 36, 4);
        frame.at(0x33389eu);
        frame.result = flags().logic(0, 4);
        frame.push(0x3338a0u, right);
        right = frame.read(0x3338a1u, frame.base + 12);
        frame.at(0x3338a4u);
        frame.scratch = flags().logic(0, 4);
        state.set(1, frame.read(0x3338a6u, right + 10, 2), 2, 0);
        frame.push(0x3338aau, frame.text);
        frame.text = frame.read(0x3338abu, frame.base + 8);
        frame.store(0x3338aeu, lost_bits(), 4, frame.result);
        frame.store(0x3338b1u, accumulator(), 4, frame.result);
        frame.store(0x3338b4u, accumulator() + 4, 4, frame.result);
        frame.store(0x3338b7u, accumulator() + 8, 4, frame.result);
        state.set(0, frame.read(0x3338bau, frame.text + 10, 2), 2, 0);
        frame.push(0x3338beu, sign);
        frame.at(0x3338bfu);
        sign = frame.scratch;
        frame.at(0x3338c1u);
        frame.cursor = 0x7fffu;
        frame.at(0x3338c6u);
        frame.scratch = flags().logic(frame.scratch & frame.cursor, 4);
        frame.at(0x3338c8u);
        sign = flags().logic(sign ^ frame.result, 4);
        frame.at(0x3338cau);
        frame.result = flags().logic(frame.result & frame.cursor, 4);
        frame.at(0x3338ccu);
        sign = flags().logic(sign & 0x8000u, 4);
        frame.at(0x3338d2u);
        flags().minus(std::uint16_t(frame.result), 0x7fffu, 2);
        frame.at(0x3338d6u);
        frame.cursor = frame.scratch + frame.result;
        frame.store(0x3338d9u, exponent_sum(), 4, frame.cursor);
        frame.at(0x3338dcu);
        if (!flags().cf) return Input::saturated;
        frame.at(0x3338e2u);
        flags().minus(std::uint16_t(frame.scratch), 0x7fffu, 2);
        frame.at(0x3338e7u);
        if (!flags().cf) return Input::saturated;
        frame.at(0x3338edu);
        flags().minus(std::uint16_t(frame.cursor), 0xbffdu, 2);
        frame.at(0x3338f2u);
        if (!flags().cf && !flags().zf) return Input::saturated;
        frame.at(0x3338f8u);
        flags().minus(std::uint16_t(frame.cursor), 0x3fbfu, 2);
        frame.at(0x3338fdu);
        if (flags().cf || flags().zf) {
            frame.at(0x3338ffu);
            frame.result = flags().logic(0, 4);
            frame.at(0x333901u);
            return Input::shared_zero;
        }
        return classify_zero_operands();
    }

    Input classify_zero_operands() {
        frame.at(0x333903u);
        flags().logic(std::uint16_t(frame.result), 2);
        frame.at(0x333906u);
        frame.cursor = 0x7fffffffu;
        frame.at(0x33390bu);
        if (flags().zf) {
            frame.modify(0x33390du, exponent_sum(), 4,
                [&](auto value) { return flags().increment(value, 4, false); });
            frame.at(0x333910u);
            frame.result = flags().logic(0, 4);
            flags().logic(frame.read(0x333912u, frame.text + 8) & frame.cursor, 4);
            frame.at(0x333915u);
            if (flags().zf) {
                flags().minus(frame.read(0x333917u, frame.text + 4), frame.result, 4);
                frame.at(0x33391au);
                if (flags().zf) {
                    flags().minus(frame.read(0x33391cu, frame.text), frame.result, 4);
                    frame.at(0x33391eu);
                    if (flags().zf) {
                        frame.at(0x333920u);
                        return Input::left_zero;
                    }
                }
            }
        } else {
            frame.at(0x333925u);
            frame.result = flags().logic(0, 4);
        }
        frame.at(0x333927u);
        flags().minus(std::uint16_t(frame.scratch), std::uint16_t(frame.result), 2);
        frame.at(0x33392au);
        if (!flags().zf) return Input::finite;

        frame.modify(0x33392cu, exponent_sum(), 4,
            [&](auto value) { return flags().increment(value, 4, false); });
        flags().logic(frame.read(0x33392fu, right + 8) & frame.cursor, 4);
        frame.at(0x333932u);
        if (!flags().zf) return Input::finite;
        flags().minus(frame.read(0x333934u, right + 4), frame.result, 4);
        frame.at(0x333937u);
        if (!flags().zf) return Input::finite;
        flags().minus(frame.read(0x333939u, right), frame.result, 4);
        frame.at(0x33393bu);
        return flags().zf ? Input::shared_zero : Input::finite;
    }

    void multiply_significands() {
        // Accumulate the high columns of the five-by-five 16-bit product.
        frame.store(0x33394au, frame.base - 16, 4, frame.result);
        frame.at(0x33394du);
        frame.result = accumulator() + 4;
        frame.store(0x333950u, frame.base - 4, 4, frame.result);
        frame.store(0x333953u, frame.base + 12, 4, 5);
        for (;;) {
            frame.result = frame.read(0x33395au, frame.base - 16);
            frame.at(0x33395du);
            frame.result = flags().plus(frame.result, frame.result, 4);
            flags().minus(frame.read(0x33395fu, frame.base + 12), 0, 4);
            frame.at(0x333963u);
            if (!flags().zf && flags().sf == flags().of) {
                frame.at(0x333965u);
                frame.result = flags().plus(frame.result, frame.text, 4);
                frame.store(0x333967u, frame.base - 8, 4, frame.result);
                frame.result = frame.read(0x33396au, frame.base + 12);
                frame.at(0x33396du);
                frame.scratch = right + 8;
                frame.store(0x333970u, frame.base - 12, 4, frame.scratch);
                frame.store(0x333973u, frame.base - 24, 4, frame.result);
                multiply_column();
            }
            frame.modify(0x3339aeu, frame.base - 4, 4, [&](auto value) { return flags().plus(value, 2, 4); });
            frame.modify(0x3339b2u, frame.base - 16, 4, [&](auto value) { return flags().increment(value, 4, false); });
            frame.modify(0x3339b5u, frame.base + 12, 4, [&](auto value) { return flags().increment(value, 4, true); });
            flags().minus(frame.read(0x3339b8u, frame.base + 12), 0, 4);
            frame.at(0x3339bcu);
            if (flags().zf || flags().sf != flags().of) break;
        }
    }

    void multiply_column() {
        do {
            frame.result = frame.read(0x333976u, frame.base - 12);
            frame.scratch = frame.read(0x333979u, frame.base - 8);
            frame.scratch = frame.read(0x33397cu, frame.scratch, 2);
            frame.result = frame.read(0x33397fu, frame.result, 2);
            frame.at(0x333982u);
            frame.result = flags().product(frame.result, frame.scratch);
            frame.scratch = frame.read(0x333985u, frame.base - 4);
            frame.at(0x333988u);
            frame.scratch = flags().plus(frame.scratch, std::uint32_t(-4), 4);
            frame.push(0x33398bu, frame.scratch);
            frame.push(0x33398cu, frame.result);
            frame.forward(0x33398du, frame.scratch);
            frame.call(0x33398fu, 0x333994u, add_word_with_carry<Image, State>);
            frame.discard_arguments(0x333994u, 12);
            frame.at(0x333997u);
            flags().logic(frame.result, 4);
            frame.at(0x333999u);
            if (!flags().zf) {
                frame.result = frame.read(0x33399bu, frame.base - 4);
                frame.modify(0x33399eu, frame.result, 2,
                    [&](auto value) { return flags().increment(value, 2, false); });
            }
            frame.modify(0x3339a1u, frame.base - 8, 4, [&](auto value) { return flags().plus(value, 2, 4); });
            frame.modify(0x3339a5u, frame.base - 12, 4, [&](auto value) { return flags().minus(value, 2, 4); });
            frame.modify(0x3339a9u, frame.base - 24, 4, [&](auto value) { return flags().increment(value, 4, true); });
            frame.at(0x3339acu);
        } while (!flags().zf);
    }

    void normalize() {
        frame.modify(0x3339beu, exponent_sum(), 4, [&](auto value) { return flags().plus(value, 0xc002u, 4); });
        flags().minus(frame.read(0x3339c5u, exponent_sum(), 2), 0, 2);
        frame.at(0x3339cau);
        if (!flags().zf && flags().sf == flags().of) {
            for (;;) {
                flags().logic(frame.read(0x3339ccu, accumulator() + 11, 1) & 0x80u, 1);
                frame.at(0x3339d0u);
                if (!flags().zf) break;
                frame.at(0x3339d2u);
                frame.result = accumulator();
                frame.push(0x3339d5u, frame.result);
                frame.call(0x3339d6u, 0x3339dbu, shift_significand_left<Image, State>);
                frame.modify(0x3339dbu, exponent_sum(), 4, [&](auto value) { return flags().plus(value, 0xffffu, 4); });
                flags().minus(frame.read(0x3339e2u, exponent_sum(), 2), 0, 2);
                frame.scratch = frame.pop(0x3339e7u);
                frame.at(0x3339e8u);
                if (flags().zf || flags().sf != flags().of) break;
            }
            flags().minus(frame.read(0x3339eau, exponent_sum(), 2), 0, 2);
            frame.at(0x3339efu);
            if (!flags().zf && flags().sf == flags().of) return;
        }
        frame.modify(0x3339f1u, exponent_sum(), 4, [&](auto value) { return flags().plus(value, 0xffffu, 4); });
        flags().minus(frame.read(0x3339f8u, exponent_sum(), 2), 0, 2);
        frame.at(0x3339fdu);
        if (flags().sf == flags().of) return;

        // Align a subnormal result and retain a sticky bit for rounding.
        frame.result = frame.read(0x3339ffu, exponent_sum());
        frame.at(0x333a02u);
        frame.result = flags().minus(0, frame.result, 4);
        frame.at(0x333a04u);
        right = std::uint16_t(frame.result);
        frame.modify(0x333a07u, exponent_sum(), 4, [&](auto value) { return flags().plus(value, right, 4); });
        do {
            flags().logic(frame.read(0x333a0au, accumulator(), 1) & 1u, 1);
            frame.at(0x333a0eu);
            if (!flags().zf) {
                frame.modify(0x333a10u, lost_bits(), 4,
                    [&](auto value) { return flags().increment(value, 4, false); });
            }
            frame.at(0x333a13u);
            frame.result = accumulator();
            frame.push(0x333a16u, frame.result);
            frame.call(0x333a17u, 0x333a1cu, shift_significand_right<Image, State>);
            frame.at(0x333a1cu);
            right = flags().increment(right, 4, true);
            frame.scratch = frame.pop(0x333a1du);
            frame.at(0x333a1eu);
        } while (!flags().zf);
        flags().minus(frame.read(0x333a20u, lost_bits()), 0, 4);
        frame.at(0x333a24u);
        if (!flags().zf) {
            frame.modify(0x333a26u, accumulator(), 1, [&](auto value) { return flags().logic(value | 1u, 1); });
        }
    }

    void round() {
        flags().minus(frame.read(0x333a2au, accumulator(), 2), 0x8000u, 2);
        frame.at(0x333a30u);
        if (flags().cf || flags().zf) {
            frame.result = frame.read(0x333a32u, accumulator());
            frame.at(0x333a35u);
            frame.result = flags().logic(frame.result & 0x1ffffu, 4);
            frame.at(0x333a3au);
            flags().minus(frame.result, 0x18000u, 4);
            frame.at(0x333a3fu);
            if (!flags().zf) return;
        }

        flags().minus(frame.read(0x333a41u, accumulator() + 2), 0xffffffffu, 4);
        frame.at(0x333a45u);
        if (!flags().zf) {
            frame.modify(0x333a73u, accumulator() + 2, 4, [&](auto value) { return flags().increment(value, 4, false); });
            return;
        }
        frame.modify(0x333a47u, accumulator() + 2, 4, [&](auto) { return flags().logic(0, 4); });
        flags().minus(frame.read(0x333a4bu, accumulator() + 6), 0xffffffffu, 4);
        frame.at(0x333a4fu);
        if (!flags().zf) {
            frame.modify(0x333a6eu, accumulator() + 6, 4, [&](auto value) { return flags().increment(value, 4, false); });
            frame.at(0x333a71u);
            return;
        }
        frame.modify(0x333a51u, accumulator() + 6, 4, [&](auto) { return flags().logic(0, 4); });
        flags().minus(frame.read(0x333a55u, accumulator() + 10, 2), 0xffffu, 2);
        frame.at(0x333a5bu);
        if (flags().zf) {
            frame.modify(0x333a5du, exponent_sum(), 4, [&](auto value) { return flags().increment(value, 4, false); });
            frame.store(0x333a60u, accumulator() + 10, 2, 0x8000u);
            frame.at(0x333a66u);
        } else {
            frame.modify(0x333a68u, accumulator() + 10, 2, [&](auto value) { return flags().increment(value, 2, false); });
            frame.at(0x333a6cu);
        }
    }

    void publish_saturation() {
        frame.at(0x333a9au);
        frame.state.set(7, flags().minus(0, std::uint16_t(sign), 2), 2, 0);
        frame.at(0x333a9du);
        sign = flags().borrow(sign, sign, 4);
        frame.modify(0x333a9fu, frame.text + 4, 4, [&](auto) { return flags().logic(0, 4); });
        frame.at(0x333aa3u);
        sign = flags().logic(sign & 0x80000000u, 4);
        frame.at(0x333aa9u);
        sign = flags().plus(sign, 0x7fff8000u, 4);
        frame.modify(0x333aafu, frame.text, 4, [&](auto) { return flags().logic(0, 4); });
        frame.store(0x333ab2u, frame.text + 8, 4, sign);
    }

    void publish_finite() {
        frame.result = frame.read(0x333a76u, exponent_sum());
        frame.at(0x333a79u);
        flags().minus(std::uint16_t(frame.result), 0x7fffu, 2);
        frame.at(0x333a7du);
        if (!flags().cf) {
            publish_saturation();
            return;
        }
        frame.state.set(1, frame.read(0x333a7fu, accumulator() + 2, 2), 2, 0);
        frame.store(0x333a83u, frame.text, 2, std::uint16_t(frame.scratch));
        frame.scratch = frame.read(0x333a86u, accumulator() + 4);
        frame.store(0x333a89u, frame.text + 2, 4, frame.scratch);
        frame.scratch = frame.read(0x333a8cu, accumulator() + 8);
        frame.store(0x333a8fu, frame.text + 6, 4, frame.scratch);
        frame.at(0x333a92u);
        frame.result = flags().logic(frame.result | sign, 4);
        publish_exponent();
    }

    void publish_exponent() {
        frame.store(0x333a94u, frame.text + 10, 2, std::uint16_t(frame.result));
        frame.at(0x333a98u);
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void multiply_extended(State &state) {
    ExtendedProduct<Image, State> product{{state}};
    auto &frame = product.frame;
    using Input = typename ExtendedProduct<Image, State>::Input;
    switch (product.load_operands()) {
    case Input::finite:
        product.multiply_significands();
        product.normalize();
        product.round();
        product.publish_finite();
        break;
    case Input::shared_zero:
        frame.store(0x33393du, frame.text + 8, 4, frame.result);
        frame.store(0x333940u, frame.text + 4, 4, frame.result);
        frame.store(0x333943u, frame.text, 4, frame.result);
        frame.at(0x333945u);
        break;
    case Input::left_zero:
        product.publish_exponent();
        break;
    case Input::saturated:
        product.publish_saturation();
        break;
    }
    product.sign = frame.pop(0x333ab5u);
    frame.text = frame.pop(0x333ab6u);
    product.right = frame.pop(0x333ab7u);
    frame.leave(0x333ab8u);
    (void)frame.pop(0x333ab9u);
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void scale_power_of_ten(State &state) {
    FormatterCall<State, Image> frame{state};
    auto &flags = state.flags;
    auto &table = state.gp[3];
    const auto exponent = [&] { return frame.base + 12; };
    constexpr std::uint32_t positive_powers = native_crt_image::Addresses<Image>::data(0x46ef60u, 0x469ea0u);
    constexpr std::uint32_t reciprocal_powers = native_crt_image::Addresses<Image>::data(0x46f0c0u, 0x46a000u);
    constexpr std::uint32_t factor_size = 12;
    constexpr std::uint32_t table_prefix = 8 * factor_size;
    constexpr std::uint32_t row_size = 7 * factor_size;
    frame.open(0x333abau, 0x333abbu);
    frame.at(0x333abdu);
    frame.stack = flags.minus(frame.stack, factor_size, 4);
    frame.push(0x333ac0u, table);
    frame.at(0x333ac1u);
    table = positive_powers;
    frame.at(0x333ac6u);
    frame.scratch = flags.logic(0, 4);
    frame.at(0x333ac8u);
    table = flags.minus(table, table_prefix, 4);
    flags.minus(frame.read(0x333acbu, exponent()), frame.scratch, 4);
    frame.at(0x333aceu);

    if (!flags.zf) {
        frame.at(0x333ad0u);
        if (flags.sf != flags.of) {
            frame.modify(0x333ad2u, exponent(), 4, [&](auto value) { return flags.minus(0, value, 4); });
            frame.at(0x333ad5u);
            table = reciprocal_powers;
            frame.at(0x333adau);
            table = flags.minus(table, table_prefix, 4);
        }
        flags.minus(frame.read(0x333addu, frame.base + 16), frame.scratch, 4);
        frame.at(0x333ae0u);
        if (flags.zf) {
            frame.result = frame.read(0x333ae2u, frame.base + 8);
            frame.store(0x333ae5u, frame.result, 2, std::uint16_t(frame.scratch));
        }
        flags.minus(frame.read(0x333ae8u, exponent()), frame.scratch, 4);
        frame.at(0x333aebu);
        if (!flags.zf) {
            auto &temporary = state.gp[7];
            frame.push(0x333aedu, frame.text);
            frame.push(0x333aeeu, temporary);
            do {
                // Use one factor per nonzero base-eight digit of the exponent.
                frame.result = frame.read(0x333aefu, exponent());
                frame.modify(0x333af2u, exponent(), 4, [&](auto value) { return flags.right(value, 3, 4, true); });
                frame.at(0x333af6u);
                frame.result = flags.logic(frame.result & 7u, 4);
                frame.at(0x333af9u);
                table = flags.plus(table, row_size, 4);
                frame.at(0x333afcu);
                flags.minus(frame.result, frame.scratch, 4);
                frame.at(0x333afeu);
                if (!flags.zf) {
                    frame.at(0x333b00u);
                    frame.result *= 3u;
                    frame.at(0x333b03u);
                    frame.text = table + frame.result * 4u;
                    flags.minus(frame.read(0x333b06u, frame.text, 2), 0x8000u, 2);
                    frame.at(0x333b0bu);
                    if (!flags.cf) {
                        frame.at(0x333b0du);
                        temporary = frame.base - factor_size;
                        for (const auto site : {0x333b10u, 0x333b11u, 0x333b12u}) {
                            copy_word_and_advance(frame, site, frame.text, temporary);
                        }
                        frame.modify(0x333b13u, frame.base - factor_size + 2, 4,
                            [&](auto value) { return flags.increment(value, 4, true); });
                        frame.at(0x333b16u);
                        frame.text = frame.base - factor_size;
                    }
                    frame.push(0x333b19u, frame.text);
                    frame.forward(0x333b1au, frame.base + 8);
                    frame.call(0x333b1du, 0x333b22u, multiply_extended<Image, State>);
                    frame.scratch = frame.pop(0x333b22u);
                    frame.scratch = frame.pop(0x333b23u);
                    frame.at(0x333b24u);
                    frame.scratch = flags.logic(0, 4);
                }
                flags.minus(frame.read(0x333b26u, exponent()), frame.scratch, 4);
                frame.at(0x333b29u);
            } while (!flags.zf);
            temporary = frame.pop(0x333b2bu);
            frame.text = frame.pop(0x333b2cu);
        }
    }
    table = frame.pop(0x333b2du);
    frame.leave(0x333b2eu);
    (void)frame.pop(0x333b2fu);
}

} // namespace halo2::native_tu15_crt_float
