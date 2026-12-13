#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "rendering/models/native_tu15_model_color.hpp"

namespace halo2::model_color_detail {

template<class Stack>
void publish_rounding(Stack& stack, std::uint16_t status) {
    stack.status = (stack.status & ~0x200u) | (status & 0x200u);
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline long double load_channel(std::uint32_t bits) {
    long double result;
    asm volatile("flds %1; fstpt %0" : "=m"(result) : "m"(bits) : "st");
    return result;
}

// The original memory-source operations take their single directly from the
// live color table. Copying it through a native float conversion would quiet
// a signaling NaN before the arithmetic instruction.
template<bool Multiply, class Stack>
void apply_color_constant(Stack& stack, std::uint32_t bits) {
    long double result;
    std::uint16_t status;
    if constexpr (Multiply) {
        asm volatile("fldt %2; fmuls %3; fnstsw %1; fstpt %0"
            : "=m"(result), "=m"(status) : "m"(stack.st(0)), "m"(bits) : "st");
    } else {
        asm volatile("fldt %2; fadds %3; fnstsw %1; fstpt %0"
            : "=m"(result), "=m"(status) : "m"(stack.st(0)), "m"(bits) : "st");
    }
    stack.st(0) = result;
    publish_rounding(stack, status);
}

template<class Stack>
void scale_channel(Stack& stack, unsigned channel) {
    auto& value = stack.st(channel);
    long double result;
    std::uint16_t status;
    asm volatile("fldt %2; fldt %3; fmul %%st,%%st(1); fnstsw %1;"
                 "fstp %%st(0); fstpt %0"
        : "=m"(result), "=m"(status)
        : "m"(value), "m"(stack.st(0)) : "st", "st(1)");
    value = result;
    publish_rounding(stack, status);
}
#endif

template<class State, class Convert>
void spill_channel(State& state, std::uint32_t site, std::uint32_t address, Convert convert) {
    using physics_contact_runtime_detail::source_load_x87_exception_flags;
    using physics_contact_runtime_detail::source_x87_exception_flags;
    const auto prior = source_x87_exception_flags();
    const auto result = convert(state.fp.st(0));
    const auto retired = source_x87_exception_flags();
    if (retired != prior) source_load_x87_exception_flags(prior);
    const auto commit = [&] {
        if (retired != prior) source_load_x87_exception_flags(retired);
        publish_rounding(state.fp, result.status);
        state.fp.pop();
    };
    if (state.observe) {
        const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
            commit();
            state.observe(store);
        };
        physics_step_detail::w(state.memory, observe, site, address, 4u, result.bits);
    } else {
        physics_step_detail::w(state.memory, state.observe, site, address, 4u, result.bits);
        commit();
    }
}

template<bool Literal, class State>
void unpack_observed(State& state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    auto& fp = state.fp;
    const auto get = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };
    const auto load_scaled = [&](std::uint32_t integer_pc, std::uint32_t sign_pc,
                                 std::uint32_t adjust_pc, std::uint32_t scale_pc) {
        port.at(integer_pc);
        fp.push(static_cast<long double>(signed_word(get(g[esp]))));
        port.at(sign_pc);
        if (flags.sf != flags.of) {
            port.at(adjust_pc);
            apply_color_constant<false>(fp, get(0x46a0c8u));
        }
        port.at(scale_pc);
        apply_color_constant<true>(fp, get(0x46a0c4u));
    };
    const auto save = [&](std::uint32_t site, std::uint32_t offset) {
        port.at(site);
        spill_channel(state, site, g[eax] + offset, prt_basis_detail::round_single);
    };

    port.at(0x1346c0u);
    native_crt_stack::push(state, 0x1346c0u, g[ecx]);
    port.at(0x1346c1u); g[edx] = g[ecx];
    port.at(0x1346c3u); g[edx] = flags.right(g[edx], 16u, 4u, false);
    port.at(0x1346c6u); g[edx] = flags.logic(g[edx] & 255u, 4u);
    port.at(0x1346ccu); flags.logic(g[edx], 4u);
    port.store(0x1346ceu, g[esp], 4u, g[edx]);
    load_scaled(0x1346d1u, 0x1346d4u, 0x1346d6u, 0x1346dcu);

    port.at(0x1346e2u); g[edx] = g[ecx];
    port.at(0x1346e4u); g[edx] = flags.right(g[edx], 8u, 4u, false);
    port.at(0x1346e7u); g[edx] = flags.logic(g[edx] & 255u, 4u);
    port.at(0x1346edu); flags.logic(g[edx], 4u);
    save(0x1346efu, 0u);
    port.store(0x1346f1u, g[esp], 4u, g[edx]);
    load_scaled(0x1346f4u, 0x1346f7u, 0x1346f9u, 0x1346ffu);

    port.at(0x134705u); g[ecx] = flags.logic(g[ecx] & 255u, 4u);
    port.at(0x13470bu); flags.logic(g[ecx], 4u);
    port.store(0x13470du, g[esp], 4u, g[ecx]);
    save(0x134710u, 4u);
    load_scaled(0x134713u, 0x134716u, 0x134718u, 0x13471eu);
    save(0x134724u, 8u);
    g[ecx] = port.pop(0x134727u);
    port.ret(0x134728u, 0u);
#else
    (void)state;
    throw std::runtime_error("Native model RGB unpacking requires x87 arithmetic");
#endif
}

template<bool Literal, class State>
void pack_observed(State& state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    auto& fp = state.fp;
    const auto store = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value) {
        port.store(site, g[esp] + offset, 4u, value);
    };
    const auto read = [&](std::uint32_t offset) {
        return physics_step_detail::r(state.memory, g[esp] + offset);
    };
    const auto encode = [&](std::uint32_t convert_pc, std::uint32_t mask_pc) {
        port.at(convert_pc);
        spill_channel(state, convert_pc, g[esp], integer_single);
        port.at(mask_pc);
        const auto value = flags.logic(read(0u) & 255u, 4u);
        physics_step_detail::w(state.memory, state.observe, mask_pc, g[esp], 4u, value);
    };
    const auto append = [&](std::uint32_t shift_pc, std::uint32_t merge_pc, unsigned count) {
        port.at(shift_pc);
        const auto value = flags.shift(read(0u), count, 4u);
        physics_step_detail::w(state.memory, state.observe, shift_pc, g[esp], 4u, value);
        port.at(merge_pc);
        g[edx] = flags.logic(g[edx] | read(0u), 4u);
    };

    port.at(0x1349e0u); g[esp] = flags.minus(g[esp], 8u, 4u);
    state.xmm[0] = scalar(port.read(0x1349e3u, 0x46a148u, 4u));
    store(0x1349ebu, 4u, bits(state.xmm[0]));
    store(0x1349f1u, 0u, 0u);
    g[edx] = port.read(0x1349f8u, g[esp] + 12u, 4u);
    fp.push(load_channel(port.read(0x1349fcu, g[edx], 4u)));
    fp.push(load_channel(port.read(0x1349feu, g[edx] + 4u, 4u)));
    fp.push(load_channel(port.read(0x134a01u, g[edx] + 8u, 4u)));
    fp.push(load_channel(port.read(0x134a04u, g[esp] + 4u, 4u)));
    port.at(0x134a08u); scale_channel(fp, 3u);
    port.at(0x134a0au); scale_channel(fp, 2u);
    port.at(0x134a0cu); scale_channel(fp, 1u); fp.pop();

    encode(0x134a0eu, 0x134a11u);
    port.at(0x134a18u); g[edx] = read(0u);
    encode(0x134a1bu, 0x134a1eu);
    append(0x134a25u, 0x134a29u, 8u);
    encode(0x134a2cu, 0x134a2fu);
    append(0x134a36u, 0x134a3au, 16u);

    store(0x134a3du, 0u, g[edx]);
    port.at(0x134a40u); g[eax] = read(0u);
    port.at(0x134a43u); g[esp] = flags.plus(g[esp], 8u, 4u);
    port.ret(0x134a46u, 0u);
#else
    (void)state;
    throw std::runtime_error("Native model RGB packing requires x87 arithmetic");
#endif
}

} // namespace halo2::model_color_detail
