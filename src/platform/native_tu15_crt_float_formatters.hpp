#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_tu15_crt_float {

// Only the call boundary retains the source registers, stack words, and
// observation tags. Each formatter owns its decisions and memory traversal.
template<class State, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15>
struct FormatterCall {
    static constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    State &state;
    std::uint32_t &result = state.gp[0];
    std::uint32_t &scratch = state.gp[1];
    std::uint32_t &cursor = state.gp[2];
    std::uint32_t &saved_decimal = state.gp[3];
    std::uint32_t &stack = state.gp[4];
    std::uint32_t &base = state.gp[5];
    std::uint32_t &text = state.gp[6];

    void at(std::uint32_t site) const {
        if (state.services.instruction) state.services.instruction(pc(site));
    }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) const {
        at(site);
        return physics_step_detail::r(state.memory, address, width);
    }
    void store(std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) const {
        at(site);
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, value);
    }
    template<class Update>
    void modify(std::uint32_t site, std::uint32_t address, unsigned width, Update update) const {
        const auto before = read(site, address, width);
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, update(before));
    }
    void push(std::uint32_t site, std::uint32_t value) const {
        at(site);
        state.push(pc(site), value);
    }
    void forward(std::uint32_t site, std::uint32_t address) const {
        const auto value = read(site, address);
        state.push(pc(site), value);
    }
    std::uint32_t pop(std::uint32_t site) const {
        at(site);
        return state.pop();
    }
    void open(std::uint32_t save_site, std::uint32_t base_site) const {
        push(save_site, base);
        at(base_site);
        base = stack;
    }
    void leave(std::uint32_t site) const {
        at(site);
        stack = base;
        base = state.pop();
    }
    void discard_arguments(std::uint32_t site, std::uint32_t bytes) const {
        at(site);
        stack = state.flags.plus(stack, bytes, 4);
    }
    template<class Child>
    void call(std::uint32_t site, std::uint32_t return_site, Child child) const {
        push(site, pc(return_site));
        child(state);
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required>
void ensure_decimal_point(State &state, Required required) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    FormatterCall<State> frame{state};
    constexpr std::uint32_t decimal_point = Address::data(0x46e8ecu, 0x46982cu);
    constexpr std::uint32_t multibyte_width = Address::data(0x46e8e8u, 0x469828u);
    constexpr std::uint32_t ctype_table = Address::data(0x46e8e0u, 0x469820u);
    constexpr unsigned digit_mask = 4;
    const auto signed_byte = [](std::uint32_t byte) {
        return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(byte)));
    };

    frame.push(pc(0x331a65u), frame.text);
    frame.text = frame.read(pc(0x331a66u), frame.stack + 8);
    frame.result = signed_byte(frame.read(pc(0x331a6au), frame.text, 1));
    frame.push(pc(0x331a6du), frame.result);
    frame.call(pc(0x331a6eu), pc(0x331a73u), [&](State &s) { required(s, pc(0x32b98du), pc(0x331a6eu)); });
    frame.at(pc(0x331a73u));
    state.flags.minus(frame.result, 'e', 4);
    frame.scratch = frame.pop(pc(0x331a76u));
    frame.at(pc(0x331a77u));

    while (!state.flags.zf) {
        frame.at(pc(0x331a79u));
        frame.text = state.flags.increment(frame.text, 4, false);
        state.flags.minus(frame.read(pc(0x331a7au), multibyte_width), 1, 4);
        frame.result = signed_byte(frame.read(pc(0x331a81u), frame.text, 1));
        frame.at(pc(0x331a84u));
        if (state.flags.zf || state.flags.sf != state.flags.of) {
            frame.scratch = frame.read(pc(0x331a92u), ctype_table);
            frame.result = frame.read(pc(0x331a98u), frame.scratch + frame.result * 2u, 1);
            frame.at(pc(0x331a9cu));
            frame.result = state.flags.logic(frame.result & digit_mask, 4);
        } else {
            frame.push(pc(0x331a86u), digit_mask);
            frame.push(pc(0x331a88u), frame.result);
            frame.call(pc(0x331a89u), pc(0x331a8eu), [&](State &s) { required(s, pc(0x32f05cu), pc(0x331a89u)); });
            frame.scratch = frame.pop(pc(0x331a8eu));
            frame.scratch = frame.pop(pc(0x331a8fu));
            frame.at(pc(0x331a90u));
        }
        frame.at(pc(0x331a9fu));
        state.flags.logic(frame.result, 4);
        frame.at(pc(0x331aa1u));
    }

    state.set(0, frame.read(pc(0x331aa3u), frame.text, 1), 1, 0);
    state.set(1, frame.read(pc(0x331aa5u), decimal_point, 1), 1, 0);
    frame.store(pc(0x331aabu), frame.text, 1, std::uint8_t(frame.scratch));
    frame.at(pc(0x331aadu));
    frame.text = state.flags.increment(frame.text, 4, false);
    do {
        state.set(1, frame.read(pc(0x331aaeu), frame.text, 1), 1, 0);
        frame.store(pc(0x331ab0u), frame.text, 1, std::uint8_t(frame.result));
        frame.at(pc(0x331ab2u));
        state.set(0, std::uint8_t(frame.scratch), 1, 0);
        state.set(1, frame.read(pc(0x331ab4u), frame.text, 1), 1, 0);
        frame.at(pc(0x331ab6u));
        frame.text = state.flags.increment(frame.text, 4, false);
        frame.at(pc(0x331ab7u));
        state.flags.logic(std::uint8_t(frame.scratch), 1);
        frame.at(pc(0x331ab9u));
    } while (!state.flags.zf);
    frame.text = frame.pop(pc(0x331abbu));
    (void)frame.pop(pc(0x331abcu));
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void trim_fraction(State &state) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    FormatterCall<State> frame{state};
    constexpr std::uint32_t decimal_point = Address::data(0x46e8ecu, 0x46982cu);
    frame.result = frame.read(pc(0x331abdu), frame.stack + 4);
    frame.push(pc(0x331ac1u), frame.saved_decimal);
    state.set(3, frame.read(pc(0x331ac2u), decimal_point, 1), 1, 0);
    frame.at(pc(0x331ac8u));

    // Find the decimal separator, then advance to the exponent or terminator.
    for (;;) {
        state.set(1, frame.read(pc(0x331acfu), frame.result, 1), 1, 0);
        frame.at(pc(0x331ad1u));
        state.flags.logic(std::uint8_t(frame.scratch), 1);
        frame.at(pc(0x331ad3u));
        if (state.flags.zf) break;
        frame.at(pc(0x331acau));
        state.flags.minus(std::uint8_t(frame.scratch), std::uint8_t(frame.saved_decimal), 1);
        frame.at(pc(0x331accu));
        if (state.flags.zf) break;
        frame.at(pc(0x331aceu));
        frame.result = state.flags.increment(frame.result, 4, false);
    }
    state.set(1, frame.read(pc(0x331ad5u), frame.result, 1), 1, 0);
    frame.at(pc(0x331ad7u));
    frame.result = state.flags.increment(frame.result, 4, false);
    frame.at(pc(0x331ad8u));
    state.flags.logic(std::uint8_t(frame.scratch), 1);
    frame.at(pc(0x331adau));

    if (!state.flags.zf) {
        frame.at(pc(0x331adcu));
        for (;;) {
            state.set(1, frame.read(pc(0x331ae9u), frame.result, 1), 1, 0);
            frame.at(pc(0x331aebu));
            state.flags.logic(std::uint8_t(frame.scratch), 1);
            frame.at(pc(0x331aedu));
            if (state.flags.zf) break;
            frame.at(pc(0x331adeu));
            state.flags.minus(std::uint8_t(frame.scratch), 'e', 1);
            frame.at(pc(0x331ae1u));
            if (state.flags.zf) break;
            frame.at(pc(0x331ae3u));
            state.flags.minus(std::uint8_t(frame.scratch), 'E', 1);
            frame.at(pc(0x331ae6u));
            if (state.flags.zf) break;
            frame.at(pc(0x331ae8u));
            frame.result = state.flags.increment(frame.result, 4, false);
        }

        // Remove trailing zeroes and a redundant separator, then move the suffix.
        frame.at(pc(0x331aefu));
        frame.cursor = frame.result;
        do {
            frame.at(pc(0x331af1u));
            frame.result = state.flags.increment(frame.result, 4, true);
            state.flags.minus(frame.read(pc(0x331af2u), frame.result, 1), '0', 1);
            frame.at(pc(0x331af5u));
        } while (state.flags.zf);
        state.flags.minus(frame.read(pc(0x331af7u), frame.result, 1), std::uint8_t(frame.saved_decimal), 1);
        frame.at(pc(0x331af9u));
        if (state.flags.zf) {
            frame.at(pc(0x331afbu));
            frame.result = state.flags.increment(frame.result, 4, true);
        }
        do {
            state.set(1, frame.read(pc(0x331afcu), frame.cursor, 1), 1, 0);
            frame.at(pc(0x331afeu));
            frame.result = state.flags.increment(frame.result, 4, false);
            frame.at(pc(0x331affu));
            frame.cursor = state.flags.increment(frame.cursor, 4, false);
            frame.at(pc(0x331b00u));
            state.flags.logic(std::uint8_t(frame.scratch), 1);
            frame.store(pc(0x331b02u), frame.result, 1, std::uint8_t(frame.scratch));
            frame.at(pc(0x331b04u));
        } while (!state.flags.zf);
    }
    frame.saved_decimal = frame.pop(pc(0x331b06u));
    (void)frame.pop(pc(0x331b07u));
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Load>
void nonnegative_float(State &state, Load load) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    FormatterCall<State> frame{state};
    constexpr std::uint32_t comparison_zero = Address::data(0x46a0f0u, 0x465050u);
    const auto value = [&](std::uint32_t address) {
        return static_cast<long double>(std::bit_cast<double>(load(state.memory, address)));
    };
    frame.result = frame.read(pc(0x331b08u), frame.stack + 4);
    frame.at(pc(0x331b0cu));
    state.fp.push(value(frame.result));
    state.fp.status &= ~0x200u;
    frame.at(pc(0x331b0eu));
    state.fp.comparison(value(comparison_zero), 1);
    frame.at(pc(0x331b14u));
    state.set(0, state.fp.word(), 2, 0);
    frame.at(pc(0x331b16u));
    state.flags.logic((frame.result >> 8) & 1u, 1);
    frame.at(pc(0x331b19u));
    if (state.flags.zf) {
        frame.at(pc(0x331b1bu));
        frame.result = state.flags.logic(0, 4);
        frame.at(pc(0x331b1du));
        frame.result = state.flags.increment(frame.result, 4, false);
        (void)frame.pop(pc(0x331b1eu));
    } else {
        frame.at(pc(0x331b1fu));
        frame.result = state.flags.logic(0, 4);
        (void)frame.pop(pc(0x331b21u));
    }
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Wide, class Narrow>
void parse_float_result(State &state, Wide wide, Narrow narrow) {
    FormatterCall<State, Image> frame{state};
    frame.open(0x331b22u, 0x331b23u);
    frame.push(0x331b25u, frame.scratch);
    frame.push(0x331b26u, frame.scratch);
    state.flags.minus(frame.read(0x331b27u, frame.base + 8), 0, 4);
    frame.forward(0x331b2bu, frame.base + 16);
    frame.at(0x331b2eu);
    if (!state.flags.zf) {
        frame.at(0x331b30u);
        frame.result = frame.base - 8;
        frame.push(0x331b33u, frame.result);
        frame.call(0x331b34u, 0x331b39u, wide);
        frame.result = frame.read(0x331b39u, frame.base + 12);
        frame.scratch = frame.pop(0x331b3cu);
        frame.scratch = frame.pop(0x331b3du);
        frame.scratch = frame.read(0x331b3eu, frame.base - 8);
        frame.store(0x331b41u, frame.result, 4, frame.scratch);
        frame.scratch = frame.read(0x331b43u, frame.base - 4);
        frame.store(0x331b46u, frame.result + 4, 4, frame.scratch);
        frame.leave(0x331b49u);
        (void)frame.pop(0x331b4au);
    } else {
        frame.at(0x331b4bu);
        frame.result = frame.base + 8;
        frame.push(0x331b4eu, frame.result);
        frame.call(0x331b4fu, 0x331b54u, narrow);
        frame.result = frame.read(0x331b54u, frame.base + 12);
        frame.scratch = frame.pop(0x331b57u);
        frame.scratch = frame.pop(0x331b58u);
        frame.scratch = frame.read(0x331b59u, frame.base + 8);
        frame.store(0x331b5cu, frame.result, 4, frame.scratch);
        frame.leave(0x331b5eu);
        (void)frame.pop(0x331b5fu);
    }
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Scientific, class Fixed, class General>
void format_float(State &state, Scientific scientific, Fixed fixed, General general) {
    FormatterCall<State, Image> frame{state};
    frame.open(0x331e10u, 0x331e11u);
    const auto accepts = [&](std::uint32_t read_site, std::uint32_t branch_site, char format) {
        state.flags.minus(frame.read(read_site, frame.base + 16), format, 4);
        frame.at(branch_site);
        return state.flags.zf;
    };
    if (accepts(0x331e13u, 0x331e17u, 'e') || accepts(0x331e19u, 0x331e1du, 'E')) {
        frame.forward(0x331e4bu, frame.base + 24);
        frame.forward(0x331e4eu, frame.base + 20);
        frame.forward(0x331e51u, frame.base + 12);
        frame.forward(0x331e54u, frame.base + 8);
        frame.call(0x331e57u, 0x331e5cu, scientific);
    } else if (accepts(0x331e1fu, 0x331e23u, 'f')) {
        frame.forward(0x331e25u, frame.base + 20);
        frame.forward(0x331e28u, frame.base + 12);
        frame.forward(0x331e2bu, frame.base + 8);
        frame.call(0x331e2eu, 0x331e33u, fixed);
        frame.discard_arguments(0x331e33u, 12);
        frame.base = frame.pop(0x331e36u);
        (void)frame.pop(0x331e37u);
        return;
    } else {
        frame.forward(0x331e38u, frame.base + 24);
        frame.forward(0x331e3bu, frame.base + 20);
        frame.forward(0x331e3eu, frame.base + 12);
        frame.forward(0x331e41u, frame.base + 8);
        frame.call(0x331e44u, 0x331e49u, general);
        frame.at(0x331e49u);
    }
    frame.discard_arguments(0x331e5cu, 16);
    frame.base = frame.pop(0x331e5fu);
    (void)frame.pop(0x331e60u);
}

enum class FloatWidth { binary32, binary64 };

template<FloatWidth Width, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Convert>
void convert_float_width(State &state, Convert convert) {
    struct Conversion {
        std::uint32_t format, format_site, output_site, input_site, call_site, cleanup_site, return_site;
    };
    constexpr Conversion conversion = Width == FloatWidth::binary64
        ? Conversion{native_crt_image::Addresses<Image>::data(0x46ef2cu, 0x469e6cu), 0x332dffu, 0x332e04u, 0x332e08u, 0x332e0cu, 0x332e11u, 0x332e14u}
        : Conversion{native_crt_image::Addresses<Image>::data(0x46ef44u, 0x469e84u), 0x332e15u, 0x332e1au, 0x332e1eu, 0x332e22u, 0x332e27u, 0x332e2au};
    FormatterCall<State, Image> frame{state};
    frame.push(conversion.format_site, conversion.format);
    // Each push changes the stack base for the next inbound argument.
    frame.forward(conversion.output_site, frame.stack + 12);
    frame.forward(conversion.input_site, frame.stack + 12);
    frame.call(conversion.call_site, conversion.cleanup_site, convert);
    frame.discard_arguments(conversion.cleanup_site, 12);
    (void)frame.pop(conversion.return_site);
}

template<FloatWidth Width, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Parse, class Convert>
void parse_then_convert(State &state, Parse parse, Convert convert) {
    struct CallSites {
        std::uint32_t open, base, reserve, zero;
        std::array<std::uint32_t, 4> defaults;
        std::uint32_t input, end_pointer, push_end, input_cell, push_cell, parse_call;
        std::uint32_t forward_output, restore_cell, forward_cell, convert_call;
        std::uint32_t cleanup, leave, ret;
    };
    constexpr CallSites sites = Width == FloatWidth::binary64
        ? CallSites{0x332e2bu, 0x332e2cu, 0x332e2eu, 0x332e31u,
            {0x332e33u, 0x332e34u, 0x332e35u, 0x332e36u},
            0x332e37u, 0x332e3au, 0x332e3du, 0x332e3eu, 0x332e41u, 0x332e42u,
            0x332e47u, 0x332e4au, 0x332e4du, 0x332e4eu, 0x332e53u, 0x332e56u, 0x332e57u}
        : CallSites{0x332e58u, 0x332e59u, 0x332e5bu, 0x332e5eu,
            {0x332e60u, 0x332e61u, 0x332e62u, 0x332e63u},
            0x332e64u, 0x332e67u, 0x332e6au, 0x332e6bu, 0x332e6eu, 0x332e6fu,
            0x332e74u, 0x332e77u, 0x332e7au, 0x332e7bu, 0x332e80u, 0x332e83u, 0x332e84u};
    constexpr std::uint32_t extended_result_size = 12;
    constexpr std::uint32_t pointer_size = 4;
    constexpr std::uint32_t local_size = extended_result_size + pointer_size;
    FormatterCall<State, Image> frame{state};
    frame.open(sites.open, sites.base);
    frame.at(sites.reserve);
    frame.stack = state.flags.minus(frame.stack, local_size, 4);
    frame.at(sites.zero);
    frame.result = state.flags.logic(0, 4);
    for (auto site : sites.defaults) frame.push(site, frame.result);
    frame.forward(sites.input, frame.base + 12);
    frame.at(sites.end_pointer);
    frame.result = frame.base - pointer_size;
    frame.push(sites.push_end, frame.result);
    frame.at(sites.input_cell);
    frame.result = frame.base - local_size;
    frame.push(sites.push_cell, frame.result);
    frame.call(sites.parse_call, sites.forward_output, parse);

    frame.forward(sites.forward_output, frame.base + 8);
    frame.at(sites.restore_cell);
    frame.result = frame.base - local_size;
    frame.push(sites.forward_cell, frame.result);
    frame.call(sites.convert_call, sites.cleanup, convert);
    frame.discard_arguments(sites.cleanup, 9 * pointer_size);
    frame.leave(sites.leave);
    (void)frame.pop(sites.ret);
}

} // namespace halo2::native_tu15_crt_float
