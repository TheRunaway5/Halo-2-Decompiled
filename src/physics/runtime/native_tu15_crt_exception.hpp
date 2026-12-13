#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_exception {
using namespace native_object_tick_detail::boundary;

// The reporter decrements the CRT result code until it selects a
// floating-point exception mask or normalizes the math-error type.
struct ExceptionCase {
    std::uint32_t decrement;
    std::uint32_t branch;
    std::uint32_t push;
    std::uint32_t jump;
    std::uint32_t mask;
};
inline constexpr ExceptionCase exception_cases[]{
    {0u, 0x33350cu, 0x333539u, 0u, 8u},
    {0x33350eu, 0x33350fu, 0x333535u, 0x333537u, 4u},
    {0x333511u, 0x333512u, 0x333531u, 0x333533u, 0x11u},
    {0x333514u, 0x333515u, 0x33352du, 0x33352fu, 0x12u},
    {0x333517u, 0x333518u, 0x333539u, 0u, 8u},
    {0x33351au, 0u, 0u, 0u, 0u},
    {0x33351bu, 0x33351cu, 0u, 0u, 0u},
    {0x33351eu, 0x33351fu, 0x333521u, 0x333523u, 0x10u},
};

template<bool Literal, class State, class Route, class Read64, class Spill>
void report(State &state, Route route, Read64 read64, Spill spill) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &fp = state.fp;
    p.push(0x3334f0u, g[ebp]);
    p.at(0x3334f1u); g[ebp] = g[esp];
    p.at(0x3334f3u); g[esp] = flags.logic(g[esp] & ~0xfu, 4);
    p.at(0x3334f6u); g[esp] = flags.minus(g[esp], 0x74u, 4);
    g[eax] = p.read(0x3334f9u, g[ebp] + 0x10u, 4);
    g[ecx] = p.read(0x3334fcu, g[eax], 2);
    p.push(0x3334ffu, g[ebx]);
    p.push(0x333500u, g[esi]);
    g[esi] = p.read(0x333501u, g[ebp] + 0xcu, 4);
    g[eax] = p.read(0x333504u, g[esi], 4);
    p.at(0x333506u); g[eax] = flags.increment(g[eax], 4, true);
    p.push(0x333507u, g[edi]);
    p.store(0x333508u, g[esp] + 0xcu, 4, g[ecx]);

    const ExceptionCase *selected = nullptr;
    for (const auto &path : exception_cases) {
        if (path.decrement) {
            p.at(path.decrement); g[eax] = flags.increment(g[eax], 4, true);
        }
        if (!path.branch) continue;
        p.at(path.branch);
        if (flags.zf) {
            selected = &path;
            break;
        }
    }

    if (selected && !selected->mask) {
        p.store(0x333525u, g[esi], 4, 1u);
        p.at(0x33352bu);
    }
    if (selected && selected->mask) {
        p.push(selected->push, selected->mask);
        if (selected->jump) p.at(selected->jump);
        g[ebx] = p.pop(0x33353bu);
        p.push(0x33353cu, g[ecx]);
        p.at(0x33353du); g[edi] = g[esi] + 0x18u;
        p.push(0x333540u, g[edi]);
        p.push(0x333541u, g[ebx]);
        p.call_routed(route, 0x333542u, 0x333547u, 0x32e7b5u);
        p.at(0x333547u); g[esp] = flags.plus(g[esp], 0xcu, 4);
        p.at(0x33354au); flags.logic(g[eax], 4);
        p.at(0x33354cu);
        if (flags.zf) {
            g[eax] = p.read(0x33354eu, g[ebp] + 8u, 4);
            p.at(0x333551u); flags.minus(g[eax], 0x10u, 4);
            p.at(0x333554u);
            if (!flags.zf) {
                p.at(0x333556u); flags.minus(g[eax], 0x16u, 4);
                p.at(0x333559u);
                if (!flags.zf) {
                    p.at(0x33355bu); flags.minus(g[eax], 0x1du, 4);
                    p.at(0x33355eu);
                }
            }
            if (flags.zf) {
                g[ecx] = p.read(0x333567u, g[esp] + 0x50u, 4);
                p.at(0x33356bu);
                fp.push(static_cast<long double>(std::bit_cast<double>(read64(state.memory, g[esi] + 0x10u))));
                fp.status &= ~0x200u;
                p.at(0x33356eu); g[ecx] = flags.logic(g[ecx] & 0xffffffe3u, 4);
                p.at(0x333571u);
                physics_step_detail::w(state.memory, state.observe, 0x333571u, g[esp] + 0x40u, 8,
                                       spill(fp.st(0), fp.status));
                fp.pop();
                p.at(0x333575u); g[ecx] = flags.logic(g[ecx] | 3u, 4);
                p.store(0x333578u, g[esp] + 0x50u, 4, g[ecx]);
            } else {
                const auto info = p.read(0x333560u, g[esp] + 0x50u, 4);
                physics_step_detail::w(state.memory, state.observe, 0x333560u, g[esp] + 0x50u, 4,
                                       flags.logic(info & ~1u, 4));
                p.at(0x333565u);
            }
            p.push(0x33357cu, g[edi]);
            p.at(0x33357du); g[ecx] = g[esi] + 8u;
            p.push(0x333580u, g[ecx]);
            p.push(0x333581u, g[eax]);
            p.push(0x333582u, g[ebx]);
            p.at(0x333583u); g[eax] = g[esp] + 0x1cu;
            p.push(0x333587u, g[eax]);
            p.at(0x333588u); g[eax] = g[esp] + 0x24u;
            p.push(0x33358cu, g[eax]);
            p.call_routed(route, 0x33358du, 0x333592u, 0x32e511u);
            p.at(0x333592u); g[esp] = flags.plus(g[esp], 0x18u, 4);
        }
    }

    p.push(0x333595u, 0xffffu);
    p.at(0x33359au); state.push(0x33359au, physics_step_detail::r(state.memory, g[esp] + 0x10u, 4));
    p.call_routed(route, 0x33359eu, 0x3335a3u, 0x32ece9u);
    flags.minus(p.read(0x3335a3u, g[esi], 4), 8u, 4);
    g[ecx] = p.pop(0x3335a6u);
    g[ecx] = p.pop(0x3335a7u);
    p.at(0x3335a8u);
    bool set_errno = true;
    if (!flags.zf) {
        flags.minus(p.read(0x3335aau, 0x46ecd0u, 4), 0u, 4);
        p.at(0x3335b1u);
        if (flags.zf) {
            p.push(0x3335b3u, g[esi]);
            p.call_routed(route, 0x3335b4u, 0x3335b9u, 0x33d1e8u);
            p.at(0x3335b9u); flags.logic(g[eax], 4);
            g[ecx] = p.pop(0x3335bbu);
            p.at(0x3335bcu); set_errno = flags.zf;
        }
    }
    if (set_errno) {
        p.at(0x3335beu); state.push(0x3335beu, physics_step_detail::r(state.memory, g[esi], 4));
        p.call_routed(route, 0x3335c0u, 0x3335c5u, 0x32e9a2u);
        g[ecx] = p.pop(0x3335c5u);
    }
    g[edi] = p.pop(0x3335c6u);
    g[esi] = p.pop(0x3335c7u);
    g[ebx] = p.pop(0x3335c8u);
    p.at(0x3335c9u); g[esp] = g[ebp];
    g[ebp] = p.pop(0x3335cbu);
    p.ret(0x3335ccu, 0);
}

template<bool Literal, class State>
void default_matherr(State &state) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.at(0x33d1e8u); state.gp[eax] = p.flags.logic(0, 4);
    p.ret(0x33d1eau, 0);
}

template<bool Literal, class State, class Route>
void math_errno(State &state, Route route) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &result = p.gp[eax];
    result = p.read(0x32e9a2u, p.gp[esp] + 4u, 4);
    p.at(0x32e9a6u); p.flags.minus(result, 1u, 4);
    p.at(0x32e9a9u);
    if (p.flags.zf) {
        p.call_routed(route, 0x32e9beu, 0x32e9c3u, 0x32f1e5u);
        p.store(0x32e9c3u, result, 4, 0x21u);
    } else {
        p.at(0x32e9abu);
        if (p.flags.sf == p.flags.of) {
            p.at(0x32e9adu); p.flags.minus(result, 3u, 4);
            p.at(0x32e9b0u);
            if (p.flags.zf || p.flags.sf != p.flags.of) {
                p.call_routed(route, 0x32e9b2u, 0x32e9b7u, 0x32f1e5u);
                p.store(0x32e9b7u, result, 4, 0x22u);
                p.ret(0x32e9bdu, 0);
                return;
            }
        }
    }
    p.ret(0x32e9c9u, 0);
}

template<bool Literal, bool Clear, class State>
void x87_status(State &state) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(Clear ? 0x32ecddu : 0x32ecd2u, p.gp[ecx]);
    if constexpr (!Clear) {
        p.at(0x32ecd3u); asm volatile("fwait");
    }
    p.store(Clear ? 0x32ecdeu : 0x32ecd4u, p.gp[esp], 2, state.fp.word());
    if constexpr (Clear) {
        p.at(0x32ece1u); asm volatile("fnclex"); state.fp.status &= 0x7f00u;
    }
    const auto word = std::uint16_t(p.read(Clear ? 0x32ece3u : 0x32ecd7u, p.gp[esp], 2));
    p.gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(word)));
    p.gp[ecx] = p.pop(Clear ? 0x32ece7u : 0x32ecdbu);
    p.ret(Clear ? 0x32ece8u : 0x32ecdcu, 0);
}

template<bool Literal, class State, class Read64, class Spill>
void scale_exponent(State &state, Read64 read64, Spill spill) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &fp = state.fp;
    p.push(0x32eb99u, g[ebp]);
    p.at(0x32eb9au); g[ebp] = g[esp];
    p.push(0x32eb9cu, g[ecx]);
    p.push(0x32eb9du, g[ecx]);
    g[eax] = p.read(0x32eb9eu, g[ebp] + 0x10u, 4);
    p.at(0x32eba1u);
    fp.push(static_cast<long double>(std::bit_cast<double>(read64(state.memory, g[ebp] + 8u))));
    fp.status &= ~0x200u;
    g[ecx] = p.read(0x32eba4u, g[ebp] + 0xeu, 4);
    p.at(0x32eba7u);
    physics_step_detail::w(state.memory, state.observe, 0x32eba7u, g[ebp] - 8u, 8, spill(fp.st(0), fp.status));
    fp.pop();
    p.at(0x32ebaau); g[eax] = p.flags.plus(g[eax], 0x3feu, 4);
    p.at(0x32ebafu); g[eax] = p.flags.shift(g[eax], 4u, 4);
    p.at(0x32ebb2u); g[ecx] = p.flags.logic(g[ecx] & 0xffff800fu, 4);
    p.at(0x32ebb8u); g[eax] = p.flags.logic(g[eax] | g[ecx], 4);
    p.store(0x32ebbau, g[ebp] - 2u, 2, g[eax] & 0xffffu);
    p.at(0x32ebbeu);
    fp.push(static_cast<long double>(std::bit_cast<double>(read64(state.memory, g[ebp] - 8u))));
    fp.status &= ~0x200u;
    p.at(0x32ebc1u); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(0x32ebc2u, 0);
}

template<bool Literal, class State, class Route>
void raise_exception(State &state, Route route) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(0x2dbf1eu, g[ebp]);
    p.at(0x2dbf1fu); g[ebp] = g[esp];
    p.at(0x2dbf21u); g[esp] = flags.minus(g[esp], 0x50u, 4);
    g[eax] = p.read(0x2dbf24u, g[ebp] + 8u, 4);
    (void)p.read(0x2dbf27u, g[ebp] - 0x48u, 4);
    physics_step_detail::w(state.memory, state.observe, 0x2dbf27u, g[ebp] - 0x48u, 4, flags.logic(0, 4));
    p.store(0x2dbf2bu, g[ebp] - 0x50u, 4, g[eax]);
    g[eax] = p.read(0x2dbf2eu, g[ebp] + 0xcu, 4);
    p.push(0x2dbf31u, g[esi]);
    g[esi] = p.read(0x2dbf32u, g[ebp] + 0x14u, 4);
    p.at(0x2dbf35u); g[eax] = flags.logic(g[eax] & 1u, 4);
    p.at(0x2dbf38u); flags.logic(g[esi], 4);
    p.store(0x2dbf3au, g[ebp] - 0x4cu, 4, g[eax]);
    p.store(0x2dbf3du, g[ebp] - 0x44u, 4, 0x2dbf1eu);
    p.at(0x2dbf44u);
    if (flags.zf) {
        (void)p.read(0x2dbf61u, g[ebp] - 0x40u, 4);
        physics_step_detail::w(state.memory, state.observe, 0x2dbf61u, g[ebp] - 0x40u, 4, flags.logic(0, 4));
    } else {
        g[ecx] = p.read(0x2dbf46u, g[ebp] + 0x10u, 4);
        p.at(0x2dbf49u); flags.minus(g[ecx], 0xfu, 4);
        p.at(0x2dbf4cu);
        if (!flags.cf && !flags.zf) {
            p.push(0x2dbf4eu, 0xfu);
            g[ecx] = p.pop(0x2dbf50u);
        }
        p.at(0x2dbf51u); flags.logic(g[ecx], 4);
        p.store(0x2dbf53u, g[ebp] - 0x40u, 4, g[ecx]);
        p.at(0x2dbf56u);
        if (!flags.zf) {
            p.push(0x2dbf58u, g[edi]);
            p.at(0x2dbf59u); g[edi] = g[ebp] - 0x3cu;
            p.at(0x2dbf5cu);
            while (g[ecx]) {
                const auto value = physics_step_detail::r(state.memory, g[esi], 4);
                physics_step_detail::w(state.memory, state.observe, 0x2dbf5cu, g[edi], 4, value);
                const auto delta = (state.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                g[esi] += delta;
                g[edi] += delta;
                --g[ecx];
                p.at(0x2dbf5cu);
            }
            g[edi] = p.pop(0x2dbf5eu);
            p.at(0x2dbf5fu);
        }
    }
    p.at(0x2dbf65u); g[eax] = g[ebp] - 0x50u;
    p.push(0x2dbf68u, g[eax]);
    const auto target = p.read(0x2dbf69u, 0x41b698u, 4);
    state.push(0x2dbf69u, 0x2dbf6fu);
    route(state, target, 0x2dbf69u);
    g[esi] = p.pop(0x2dbf6fu);
    p.at(0x2dbf70u); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(0x2dbf71u, 16);
}
} // namespace halo2::native_tu15_crt_exception
