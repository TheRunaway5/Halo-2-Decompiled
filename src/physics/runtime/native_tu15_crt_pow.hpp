#pragma once

#include "physics/runtime/native_tu15_crt_angle.hpp"

namespace halo2::native_tu15_crt_pow {
using namespace native_object_tick_detail::boundary;
using physics_step_detail::r;
using physics_step_detail::w;

inline void set_rounding_status(std::uint16_t &logical, std::uint16_t actual) {
    logical = (logical & ~0x200u) | (actual & 0x200u);
}

// Keep the extended operands and the hardware rounding direction across
// the two arithmetic stages. The observer can inspect the result at each
// original instruction boundary before the next operation changes C1.
template<bool Subtract>
long double extended_sum(long double left, long double right, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    std::uint16_t actual;
    if constexpr (Subtract) {
        asm volatile("fldt %2\n\tfldt %3\n\tfsubrp %%st,%%st(1)\n\tfnstsw %1\n\tfstpt %0"
            : "=m"(result), "=m"(actual) : "m"(left), "m"(right) : "st", "st(1)");
    } else {
        asm volatile("fldt %2\n\tfldt %3\n\tfaddp %%st,%%st(1)\n\tfnstsw %1\n\tfstpt %0"
            : "=m"(result), "=m"(actual) : "m"(left), "m"(right) : "st", "st(1)");
    }
    set_rounding_status(status, actual);
    return result;
#else
    throw std::runtime_error("Required TU1.5 extended arithmetic backend unavailable");
#endif
}

// Evaluate 2^x with an integral scale and a bounded fractional exponent.
template<bool LiteralCallbacks, class State, class Round, class ExpFraction, class Scale>
void exp2(State &state, Round round, ExpFraction fractional_exp_minus_one, Scale scale) {
    Port<State, true, LiteralCallbacks> frame{state, nullptr, nullptr, {}};
    auto &fp = state.fp;
    std::uint16_t status;

    frame.at(0x332084u);
    fp.push(fp.st(0));
    frame.at(0x332086u);
    fp.st(0) = round(fp.st(0), status);
    set_rounding_status(fp.status, status);
    frame.at(0x332088u);
    fp.st(1) = extended_sum<true>(fp.st(0), fp.st(1), fp.status);
    frame.at(0x33208au);
    std::swap(fp.st(0), fp.st(1));
    fp.status &= ~0x200u;
    frame.at(0x33208cu);
    fp.st(0) = -fp.st(0);
    fp.status &= ~0x200u;
    frame.at(0x33208eu);
    fp.st(0) = fractional_exp_minus_one(fp.st(0), status);
    set_rounding_status(fp.status, status);
    frame.at(0x332090u);
    fp.push(1.L);
    frame.at(0x332092u);
    fp.st(1) = extended_sum<false>(fp.st(1), fp.st(0), fp.status);
    fp.pop();
    frame.at(0x332094u);
    fp.st(0) = scale(fp.st(0), fp.st(1), status);
    set_rounding_status(fp.status, status);
    frame.at(0x332096u);
    fp.st(1) = fp.st(0);
    fp.status &= ~0x200u;
    fp.pop();
    frame.ret(0x332098u, 0u);
}

// The nonfinite path builds an extended argument in the source stack.
// It preserves the original sign and payload, including signaling NaNs,
// and leaves ZF set so the caller can take its nonfinite route.
template<bool LiteralCallbacks, class State, class ReadDouble, class LoadExtended>
void load_argument(State &state, ReadDouble read_double, LoadExtended load_extended) {
    Port<State, true, LiteralCallbacks> frame{state, nullptr, nullptr, {}};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    constexpr auto exponent = 0x7ff00000u;

    frame.at(0x3320c9u);
    g[eax] = r(state.memory, g[edx] + 4u, 4u);
    frame.at(0x3320ccu);
    g[eax] = flags.logic(g[eax] & exponent, 4u);
    frame.at(0x3320d1u);
    flags.minus(g[eax], exponent, 4u);
    frame.at(0x3320d6u);
    if (!flags.zf) {
        frame.at(0x3320d8u);
        state.fp.push(static_cast<long double>(std::bit_cast<double>(read_double(state.memory, g[edx]))));
        frame.ret(0x3320dau, 0u);
        return;
    }

    frame.at(0x3320dbu);
    g[eax] = r(state.memory, g[edx] + 4u, 4u);
    frame.at(0x3320deu);
    g[esp] = flags.minus(g[esp], 10u, 4u);
    frame.at(0x3320e1u);
    g[eax] = flags.logic(g[eax] | 0x7fff0000u, 4u);
    frame.at(0x3320e6u);
    w(state.memory, state.observe, 0x3320e6u, g[esp] + 6u, 4u, g[eax]);
    frame.at(0x3320eau);
    g[eax] = r(state.memory, g[edx] + 4u, 4u);
    frame.at(0x3320edu);
    g[ecx] = r(state.memory, g[edx], 4u);
    frame.at(0x3320efu);
    flags.cf = (g[eax] >> 21u) & 1u;
    flags.af = false;
    g[eax] = (g[eax] << 11u) | (g[ecx] >> 21u);
    flags.result(g[eax], 4u);
    frame.at(0x3320f3u);
    g[ecx] = flags.shift(g[ecx], 11u, 4u);
    frame.at(0x3320f6u);
    w(state.memory, state.observe, 0x3320f6u, g[esp] + 4u, 4u, g[eax]);
    frame.at(0x3320fau);
    w(state.memory, state.observe, 0x3320fau, g[esp], 4u, g[ecx]);
    frame.at(0x3320fdu);
    state.fp.push(load_extended(state.memory, g[esp]));
    frame.at(0x332100u);
    g[esp] = flags.plus(g[esp], 10u, 4u);
    frame.at(0x332103u);
    flags.logic(0u, 4u);
    frame.at(0x332108u);
    g[eax] = r(state.memory, g[edx] + 4u, 4u);
    frame.ret(0x33210bu, 0u);
}

// CL classifies the exponent as nonintegral, odd or even. Preserve the
// x87 comparisons because the original caller also observes status in AX.
template<bool LiteralCallbacks, class State, class ReadDouble, class Round>
void classify_integer_exponent(State &state, ReadDouble read_double, Round round) {
    Port<State, true, LiteralCallbacks> frame{state, nullptr, nullptr, {}};
    auto &fp = state.fp;
    auto &flags = frame.flags;
    auto &g = frame.gp;
    const auto rounded_copy = [&](std::uint32_t load, std::uint32_t round_site) {
        frame.at(load);
        fp.push(fp.st(0));
        frame.at(round_site);
        std::uint16_t status;
        fp.st(0) = round(fp.st(0), status);
        set_rounding_status(fp.status, status);
    };
    const auto publish_comparison = [&](std::uint32_t wait, std::uint32_t read, std::uint32_t publish) {
        frame.at(wait);
        asm volatile("fwait");
        frame.at(read);
        state.set(eax, fp.word(), 2u);
        frame.at(publish);
        const auto ah = g[eax] >> 8u;
        flags.cf = ah & 1u;
        flags.pf = ah & 4u;
        flags.af = ah & 16u;
        flags.zf = ah & 64u;
        flags.sf = ah & 128u;
    };
    const auto increment_class = [&](std::uint32_t site) {
        frame.at(site);
        state.set(ecx, flags.increment(g[ecx] & 255u, 1u, false), 1u);
    };

    rounded_copy(0x37cfd1u, 0x37cfd3u);
    frame.at(0x37cfd5u);
    fp.comparison(fp.st(1), 1u);
    frame.at(0x37cfd7u);
    state.set(ecx, 0u, 1u);
    publish_comparison(0x37cfd9u, 0x37cfdau, 0x37cfdcu);
    frame.at(0x37cfddu);
    if (!flags.zf) {
        frame.at(0x37cff6u);
        fp.status &= ~0x200u;
        fp.pop();
        frame.ret(0x37cff8u, 0u);
        return;
    }

    frame.at(0x37cfdfu);
    const auto by_half = std::bit_cast<double>(read_double(state.memory, 0x473360u));
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t status;
    auto &exponent = fp.st(0);
    asm volatile("fldt %0\n\tfmull %2\n\tfnstsw %1\n\tfstpt %0"
        : "+m"(exponent), "=m"(status) : "m"(by_half) : "st");
    set_rounding_status(fp.status, status);
#else
    throw std::runtime_error("Required TU1.5 extended multiply backend unavailable");
#endif
    increment_class(0x37cfe5u);
    rounded_copy(0x37cfe7u, 0x37cfe9u);
    frame.at(0x37cfebu);
    fp.comparison(fp.st(1), 2u);
    publish_comparison(0x37cfedu, 0x37cfeeu, 0x37cff0u);
    frame.at(0x37cff1u);
    if (flags.zf) increment_class(0x37cff3u);
    frame.ret(0x37cff5u, 0u);
}
} // namespace halo2::native_tu15_crt_pow
