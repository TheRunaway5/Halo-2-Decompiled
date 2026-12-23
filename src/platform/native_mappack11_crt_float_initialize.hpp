#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "platform/native_tu15_crt_float_formatters.hpp"

namespace halo2::native_mappack11_crt_float {

template<class State>
struct ControlFrame : native_tu15_crt_float::FormatterCall<State> {
    using Base = native_tu15_crt_float::FormatterCall<State>;
    explicit ControlFrame(State& state) : Base{state} {}

    void push(std::uint32_t site, std::uint32_t value) const {
        this->at(site);
        native_crt_stack::push(this->state, site, value);
    }
    void forward(std::uint32_t site, std::uint32_t address) const {
        const auto value = this->read(site, address);
        native_crt_stack::push(this->state, site, value);
    }
    template<class Child>
    void call(std::uint32_t site, std::uint32_t continuation, Child child) const {
        push(site, continuation);
        child(this->state);
    }
};

// The CRT bit conversions are shared with TU1.5 WORLD and vehicle math.
// Each caller supplies its own PC mapping and stack commit convention.
template<class State, class Frame = ControlFrame<State>>
void decode_control_word(State& state) {
    Frame frame{state};
    auto& flags = state.flags;
    auto& mode = frame.result;
    const auto raw = [&] { return frame.saved_decimal; };
    const auto decode_bit = [&](std::uint32_t test, std::uint32_t branch, std::uint32_t set,
                                unsigned bit, unsigned decoded) {
        frame.at(test);
        flags.logic(std::uint8_t(raw()) & bit, 1);
        frame.at(branch);
        if (!flags.zf) {
            frame.at(set);
            mode = flags.logic(mode | decoded, 4);
        }
    };

    frame.at(0x3276fcu);
    mode = flags.logic(0, 4);
    frame.at(0x3276feu);
    flags.logic(std::uint8_t(raw()) & 1u, 1);
    frame.at(0x327701u);
    if (!flags.zf) {
        frame.push(0x327703u, 0x10u);
        mode = frame.pop(0x327705u);
    }
    decode_bit(0x327706u, 0x327709u, 0x32770bu, 4, 8);
    decode_bit(0x32770eu, 0x327711u, 0x327713u, 8, 4);
    decode_bit(0x327716u, 0x327719u, 0x32771bu, 0x10, 2);
    decode_bit(0x32771eu, 0x327721u, 0x327723u, 0x20, 1);
    decode_bit(0x327726u, 0x327729u, 0x32772bu, 2, 0x80000u);

    auto& rounding_mask = frame.text;
    auto& precision_mask = state.gp[7];
    frame.push(0x327730u, frame.base);
    frame.at(0x327731u);
    frame.cursor = std::uint16_t(raw());
    frame.push(0x327734u, rounding_mask);
    frame.at(0x327735u);
    frame.scratch = frame.cursor;
    frame.at(0x327737u);
    rounding_mask = 0xc00u;
    frame.at(0x32773cu);
    frame.scratch = flags.logic(frame.scratch & rounding_mask, 4);
    frame.push(0x32773eu, precision_mask);
    frame.at(0x32773fu);
    precision_mask = 0x300u;
    frame.at(0x327744u);
    frame.base = 0x200u;
    frame.at(0x327749u);
    if (!flags.zf) {
        frame.at(0x32774bu);
        flags.minus(frame.scratch, 0x400u, 4);
        frame.at(0x327751u);
        if (flags.zf) {
            frame.at(0x327767u);
            mode = flags.logic(mode | 0x100u, 4);
        } else {
            frame.at(0x327753u);
            flags.minus(frame.scratch, 0x800u, 4);
            frame.at(0x327759u);
            if (flags.zf) {
                frame.at(0x327763u);
                mode = flags.logic(mode | frame.base, 4);
                frame.at(0x327765u);
            } else {
                frame.at(0x32775bu);
                flags.minus(frame.scratch, rounding_mask, 4);
                frame.at(0x32775du);
                if (flags.zf) {
                    frame.at(0x32775fu);
                    mode = flags.logic(mode | precision_mask, 4);
                    frame.at(0x327761u);
                }
            }
        }
    }

    frame.at(0x32776cu);
    frame.cursor = flags.logic(frame.cursor & precision_mask, 4);
    frame.at(0x32776eu);
    if (flags.zf) {
        frame.at(0x32777bu);
        mode = flags.logic(mode | 0x20000u, 4);
    } else {
        frame.at(0x327770u);
        flags.minus(frame.cursor, frame.base, 4);
        frame.at(0x327772u);
        if (flags.zf) {
            frame.at(0x327774u);
            mode = flags.logic(mode | 0x10000u, 4);
            frame.at(0x327779u);
        }
    }
    frame.at(0x327780u);
    flags.logic((raw() >> 8u) & 0x10u, 1);
    precision_mask = frame.pop(0x327783u);
    rounding_mask = frame.pop(0x327784u);
    frame.base = frame.pop(0x327785u);
    frame.at(0x327786u);
    if (!flags.zf) {
        frame.at(0x327788u);
        mode = flags.logic(mode | 0x40000u, 4);
    }
    (void)frame.pop(0x32778du);
}

template<class State, class Frame = ControlFrame<State>>
void encode_control_word(State& state) {
    Frame frame{state};
    auto& flags = state.flags;
    auto& word = frame.result;
    const auto packed = [&] { return frame.saved_decimal; };
    const auto encode_bit = [&](std::uint32_t test, std::uint32_t branch, std::uint32_t set,
                                unsigned bit, unsigned encoded) {
        frame.at(test);
        flags.logic(std::uint8_t(packed()) & bit, 1);
        frame.at(branch);
        if (!flags.zf) {
            frame.at(set);
            word = flags.logic(word | encoded, 4);
        }
    };
    frame.at(0x32778eu);
    word = flags.logic(0, 4);
    frame.at(0x327790u);
    flags.logic(std::uint8_t(packed()) & 0x10u, 1);
    frame.at(0x327793u);
    if (!flags.zf) {
        frame.at(0x327795u);
        word = flags.increment(word, 4, false);
    }
    encode_bit(0x327796u, 0x327799u, 0x32779bu, 8, 4);
    encode_bit(0x32779eu, 0x3277a1u, 0x3277a3u, 4, 8);
    encode_bit(0x3277a6u, 0x3277a9u, 0x3277abu, 2, 0x10);
    encode_bit(0x3277aeu, 0x3277b1u, 0x3277b3u, 1, 0x20);
    frame.at(0x3277b6u);
    flags.logic(packed() & 0x80000u, 4);
    frame.at(0x3277bcu);
    if (!flags.zf) {
        frame.at(0x3277beu);
        word = flags.logic(word | 2u, 4);
    }

    frame.at(0x3277c1u);
    frame.scratch = packed();
    frame.at(0x3277c3u);
    frame.cursor = 0x300u;
    frame.at(0x3277c8u);
    frame.scratch = flags.logic(frame.scratch & frame.cursor, 4);
    frame.push(0x3277cau, frame.text);
    frame.at(0x3277cbu);
    frame.text = 0x200u;
    frame.at(0x3277d0u);
    if (!flags.zf) {
        frame.at(0x3277d2u);
        flags.minus(frame.scratch, 0x100u, 4);
        frame.at(0x3277d8u);
        if (flags.zf) {
            frame.at(0x3277f0u);
            word = flags.logic(word | 0x400u, 4);
        } else {
            frame.at(0x3277dau);
            flags.minus(frame.scratch, frame.text, 4);
            frame.at(0x3277dcu);
            if (flags.zf) {
                frame.at(0x3277e9u);
                word = flags.logic(word | 0x800u, 4);
                frame.at(0x3277eeu);
            } else {
                frame.at(0x3277deu);
                flags.minus(frame.scratch, frame.cursor, 4);
                frame.at(0x3277e0u);
                if (flags.zf) {
                    frame.at(0x3277e2u);
                    word = flags.logic(word | 0xc00u, 4);
                    frame.at(0x3277e7u);
                }
            }
        }
    }

    frame.at(0x3277f5u);
    frame.scratch = packed();
    frame.at(0x3277f7u);
    frame.scratch = flags.logic(frame.scratch & 0x30000u, 4);
    frame.at(0x3277fdu);
    if (flags.zf) {
        frame.at(0x32780bu);
        word = flags.logic(word | frame.cursor, 4);
    } else {
        frame.at(0x3277ffu);
        flags.minus(frame.scratch, 0x10000u, 4);
        frame.at(0x327805u);
        if (flags.zf) {
            frame.at(0x327807u);
            word = flags.logic(word | frame.text, 4);
            frame.at(0x327809u);
        }
    }
    frame.at(0x32780du);
    flags.logic(packed() & 0x40000u, 4);
    frame.text = frame.pop(0x327813u);
    frame.at(0x327814u);
    if (!flags.zf) {
        frame.at(0x327816u);
        word = flags.logic(word | 0x1000u, 4);
    }
    (void)frame.pop(0x32781bu);
}

template<class State>
void update_control_word(State& state) {
    ControlFrame frame{state};
    // This owner has a cdecl mask and value. Preserve the original stack
    // stores for both the control-word spill and its eventual load operand.
    frame.push(0x327866u, frame.base);
    frame.at(0x327867u);
    frame.base = frame.stack;
    frame.push(0x327869u, frame.scratch);
    frame.push(0x32786au, frame.saved_decimal);
    frame.at(0x32786bu);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fwait" ::: "memory");
    frame.at(0x32786cu);
    state.require_x87();
    std::uint16_t current;
    asm volatile("fnstcw %0" : "=m"(current) :: "memory");
    physics_step_detail::w(state.memory, state.observe, 0x32786cu, frame.base - 4, 2, current);
#else
    throw std::runtime_error("Required MapPack11 CRT control-word backend unavailable");
#endif
    frame.saved_decimal = frame.read(0x32786fu, frame.base - 4);
    frame.call(0x327872u, 0x327877u, decode_control_word<State>);
    frame.at(0x327877u);
    frame.saved_decimal = frame.result;
    frame.result = frame.read(0x327879u, frame.base + 12);
    frame.at(0x32787cu);
    frame.result = ~frame.result;
    auto& flags = state.flags;
    frame.at(0x32787eu);
    frame.saved_decimal = flags.logic(frame.saved_decimal & frame.result, 4);
    frame.result = frame.read(0x327880u, frame.base + 8);
    frame.result = flags.logic(frame.result & frame.read(0x327883u, frame.base + 12), 4);
    frame.at(0x327886u);
    frame.saved_decimal = flags.logic(frame.saved_decimal | frame.result, 4);
    frame.call(0x327888u, 0x32788du, encode_control_word<State>);
    frame.store(0x32788du, frame.base + 12, 4, frame.result);
    frame.at(0x327890u);
    state.require_x87();
    const auto updated = std::uint16_t(physics_step_detail::r(state.memory, frame.base + 12, 2));
    if ((updated & 0x3fu) != 0x3fu)
        throw std::runtime_error("Required MapPack11 CRT unmasked x87 exception owner unavailable");
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fldcw %0" :: "m"(updated) : "memory");
#endif
    frame.at(0x327893u);
    frame.result = frame.saved_decimal;
    frame.saved_decimal = frame.pop(0x327895u);
    frame.leave(0x327896u);
    (void)frame.pop(0x327897u);
}

template<class State>
void update_precision(State& state) {
    ControlFrame frame{state};
    frame.result = frame.read(0x327898u, frame.stack + 8);
    frame.at(0x32789cu);
    // The CRT wrapper preserves the denormal-exception mask.
    frame.result = state.flags.logic(frame.result & 0xfff7ffffu, 4);
    frame.push(0x3278a1u, frame.result);
    frame.forward(0x3278a2u, frame.stack + 8);
    frame.call(0x3278a6u, 0x3278abu, update_control_word<State>);
    frame.scratch = frame.pop(0x3278abu);
    frame.scratch = frame.pop(0x3278acu);
    (void)frame.pop(0x3278adu);
}

template<class State>
void initialize_float_control(State& state) {
    ControlFrame frame{state};
    frame.push(0x32b1f3u, 0x30000u);
    frame.push(0x32b1f8u, 0x10000u);
    frame.call(0x32b1fdu, 0x32b202u, update_precision<State>);
    frame.scratch = frame.pop(0x32b202u);
    frame.scratch = frame.pop(0x32b203u);
    (void)frame.pop(0x32b204u);
}

} // namespace halo2::native_mappack11_crt_float
