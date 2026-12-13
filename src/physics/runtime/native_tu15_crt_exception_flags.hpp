#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/physics_solver_internal.hpp"

namespace halo2::native_tu15_crt_exception {
using namespace native_object_tick_detail::boundary;

template<class Frame, class Change>
void modify(Frame &frame, std::uint32_t pc, std::uint32_t address, unsigned width, Change change) {
    const auto before = frame.read(pc, address, width);
    physics_step_detail::w(frame.s.memory, frame.s.observe, pc, address, width,
                           change(before) & native_object_tick_detail::width_mask(width));
}

template<class Frame, class Read64>
void load_double(Frame &frame, std::uint32_t pc, std::uint32_t address, Read64 read64) {
    frame.at(pc);
    frame.s.fp.push(static_cast<long double>(std::bit_cast<double>(read64(frame.s.memory, address))));
}

template<class Frame, class Spill>
void spill_double(Frame &frame, std::uint32_t pc, std::uint32_t address, Spill spill) {
    frame.at(pc);
    auto &fp = frame.s.fp;
    physics_step_detail::w(frame.s.memory, frame.s.observe, pc, address, 8, spill(fp.st(0), fp.status));
    fp.pop();
}

template<class Stack>
void compare_unordered_pair(Stack &fp) {
    const auto a = fp.st(0), b = fp.st(1);
    std::uint16_t status;
    asm volatile("fldt %2\n\tfldt %1\n\tfucompp\n\tfnstsw %0"
                 : "=a"(status) : "m"(a), "m"(b) : "st", "st(1)");
    fp.status = status;
    fp.pop();
    fp.pop();
}

// The CRT raises masked x87 status bits through their original operations.
// The local spills preserve the exception and rounding side effects.
template<bool Literal, class State, class LoadExtended, class Pi, class Spill, class SpillInteger>
void generate_status(State &state, LoadExtended load_extended, Pi pi, Spill spill, SpillInteger spill_integer) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &fp = state.fp;
    const auto test = [&](std::uint32_t pc, std::uint32_t branch, unsigned mask) {
        p.at(pc); p.flags.logic(g[ecx] & mask, 1);
        p.at(branch);
        return !p.flags.zf;
    };
    const auto wait = [&](std::uint32_t pc) { p.at(pc); asm volatile("fwait"); };
    const auto fetch_status = [&](std::uint32_t pc) {
        p.at(pc); g[eax] = (g[eax] & 0xffff0000u) | fp.word();
    };
    p.push(0x32ed0du, g[ecx]);
    p.push(0x32ed0eu, g[ecx]);
    g[ecx] = (g[ecx] & 0xffffff00u) | p.read(0x32ed0fu, g[esp] + 0xcu, 1);
    if (test(0x32ed13u, 0x32ed16u, 1u)) {
        p.at(0x32ed18u); fp.push(load_extended(state.memory, 0x46e640u));
        p.at(0x32ed1eu);
        physics_step_detail::w(state.memory, state.observe, 0x32ed1eu, g[esp] + 0xcu, 4,
                               spill_integer(fp.st(0), fp.status));
        fp.pop();
        wait(0x32ed22u);
    }
    if (test(0x32ed23u, 0x32ed26u, 8u)) {
        wait(0x32ed28u);
        fetch_status(0x32ed29u);
        p.at(0x32ed2bu); fp.push(load_extended(state.memory, 0x46e640u));
        spill_double(p, 0x32ed31u, g[esp], spill);
        wait(0x32ed34u);
        wait(0x32ed35u);
        fetch_status(0x32ed36u);
    }
    if (test(0x32ed38u, 0x32ed3bu, 0x10u)) {
        p.at(0x32ed3du); fp.push(load_extended(state.memory, 0x46e64cu));
        spill_double(p, 0x32ed43u, g[esp], spill);
        wait(0x32ed46u);
    }
    if (test(0x32ed47u, 0x32ed4au, 4u)) {
        p.at(0x32ed4cu); fp.push(0.L);
        p.at(0x32ed4eu); fp.push(1.L);
        p.at(0x32ed50u); fp.st(1) = physics_solver_detail::divide(fp.st(0), fp.st(1)); fp.pop();
        p.at(0x32ed52u); (void)fp.st(0); fp.status &= ~0x200u; fp.pop();
        wait(0x32ed54u);
    }
    if (test(0x32ed55u, 0x32ed58u, 0x20u)) {
        p.at(0x32ed5au); fp.push(pi());
        spill_double(p, 0x32ed5cu, g[esp], spill);
        wait(0x32ed5fu);
    }
    g[ecx] = p.pop(0x32ed60u);
    g[ecx] = p.pop(0x32ed61u);
    p.ret(0x32ed62u, 0);
}

template<bool Literal, class State, class Read64, class Spill, class Scale>
void decompose(State &state, Read64 read64, Spill spill, Scale scale) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &fp = state.fp;
    p.push(0x32ec1eu, g[ebp]);
    p.at(0x32ec1fu); g[ebp] = g[esp];
    const auto argument = g[ebp] + 8u;
    load_double(p, 0x32ec21u, 0x46a0f0u, read64);
    load_double(p, 0x32ec27u, argument, read64);
    p.at(0x32ec2au); compare_unordered_pair(fp);
    p.at(0x32ec2cu); g[eax] = (g[eax] & 0xffff0000u) | fp.word();
    p.at(0x32ec2eu); flags.logic((g[eax] >> 8u) & 0x44u, 1);
    p.at(0x32ec31u);
    if (!flags.pf) {
        p.at(0x32ec33u); fp.push(0.L);
        p.at(0x32ec35u); g[edx] = flags.logic(0, 4);
        p.at(0x32ec37u);
    } else {
        p.at(0x32ec3cu); g[ecx] = flags.logic(0, 4);
        flags.logic(p.read(0x32ec3eu, argument + 6u, 2) & 0x7ff0u, 2);
        p.at(0x32ec44u);
        bool subnormal = false;
        if (flags.zf) {
            flags.logic(p.read(0x32ec46u, argument + 4u, 4) & 0xfffffu, 4);
            p.at(0x32ec4du);
            if (flags.zf) {
                flags.minus(p.read(0x32ec4fu, argument, 4), g[ecx], 4);
                p.at(0x32ec52u);
            }
            subnormal = !flags.zf;
        }
        if (subnormal) {
            load_double(p, 0x32ec54u, argument, read64);
            p.at(0x32ec57u); g[edx] = 0xfffffc03u;
            p.at(0x32ec5cu);
            fp.comparison(static_cast<long double>(std::bit_cast<double>(read64(state.memory, 0x46a0f0u))), 1);
            p.at(0x32ec62u); g[eax] = (g[eax] & 0xffff0000u) | fp.word();
            p.at(0x32ec64u); flags.logic((g[eax] >> 8u) & 5u, 1);
            p.at(0x32ec67u);
            if (flags.pf) {
                p.at(0x32ec6eu); g[eax] = flags.logic(0, 4);
                p.at(0x32ec70u);
            } else {
                p.at(0x32ec69u); g[eax] = flags.logic(0, 4);
                p.at(0x32ec6bu); g[eax] = flags.increment(g[eax], 4, false);
                p.at(0x32ec6cu);
            }
            // Shift the denormal significand until its implicit leading bit
            // is restored, then remove that bit and restore the sign.
            while (true) {
                flags.logic(p.read(0x32ec83u, argument + 6u, 1) & 0x10u, 1);
                p.at(0x32ec87u);
                if (!flags.zf) break;
                modify(p, 0x32ec72u, argument + 4u, 4, [&](auto value) { return flags.shift(value, 1, 4); });
                flags.logic(p.read(0x32ec75u, argument + 3u, 1) & 0x80u, 1);
                p.at(0x32ec79u);
                if (!flags.zf)
                    modify(p, 0x32ec7bu, argument + 4u, 4, [&](auto value) { return flags.logic(value | 1u, 4); });
                modify(p, 0x32ec7fu, argument, 4, [&](auto value) { return flags.shift(value, 1, 4); });
                p.at(0x32ec82u); g[edx] = flags.increment(g[edx], 4, true);
            }
            modify(p, 0x32ec89u, argument + 6u, 1, [&](auto value) { return flags.logic(value & 0xefu, 1); });
            p.at(0x32ec8du); flags.minus(g[eax], g[ecx], 4);
            p.at(0x32ec8fu);
            if (!flags.zf)
                modify(p, 0x32ec91u, argument + 7u, 1, [&](auto value) { return flags.logic(value | 0x80u, 1); });
            load_double(p, 0x32ec95u, argument, read64);
            p.push(0x32ec98u, g[ecx]);
            p.push(0x32ec99u, g[ecx]);
            p.push(0x32ec9au, g[ecx]);
            spill_double(p, 0x32ec9bu, g[esp], spill);
            p.call(0x32ec9eu, 0x32eca3u, 0x32eb99u, scale);
            p.at(0x32eca3u); g[esp] = flags.plus(g[esp], 0xcu, 4);
            p.at(0x32eca6u);
        } else {
            load_double(p, 0x32eca8u, argument, read64);
            p.push(0x32ecabu, g[ecx]);
            p.push(0x32ecacu, g[ecx]);
            p.push(0x32ecadu, g[ecx]);
            spill_double(p, 0x32ecaeu, g[esp], spill);
            p.call(0x32ecb1u, 0x32ecb6u, 0x32eb99u, scale);
            g[edx] = p.read(0x32ecb6u, argument + 6u, 4);
            p.at(0x32ecb9u); g[edx] = flags.right(g[edx], 4, 4, false);
            p.at(0x32ecbcu); g[edx] = flags.logic(g[edx] & 0x7ffu, 4);
            p.at(0x32ecc2u); g[esp] = flags.plus(g[esp], 0xcu, 4);
            p.at(0x32ecc5u); g[edx] = flags.minus(g[edx], 0x3feu, 4);
        }
    }
    g[eax] = p.read(0x32eccbu, g[ebp] + 0x10u, 4);
    p.store(0x32ecceu, g[eax], 4, g[edx]);
    g[ebp] = p.pop(0x32ecd0u);
    p.ret(0x32ecd1u, 0);
}

template<class Frame, class Read64, class Spill>
void overflow_result(Frame &p, Read64 read64, Spill spill) {
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &fp = p.s.fp;
    g[eax] = p.read(0x32e816u, g[ebp] + 0x10u, 4);
    g[ecx] = p.pop(0x32e819u);
    p.at(0x32e81au); g[ecx] = 0xc00u;
    p.at(0x32e81fu); g[eax] = flags.logic(g[eax] & g[ecx], 4);
    p.at(0x32e821u);
    const auto load_sign = [&](std::uint32_t pointer, std::uint32_t load, std::uint32_t compare) {
        g[ecx] = p.read(pointer, g[ebp] + 0xcu, 4);
        load_double(p, load, g[ecx], read64);
        p.at(compare);
        fp.comparison(static_cast<long double>(std::bit_cast<double>(read64(p.s.memory, 0x46a0f0u))), 1);
    };
    const auto read_sign = [&](std::uint32_t status, std::uint32_t test, std::uint32_t branch) {
        p.at(status); g[eax] = (g[eax] & 0xffff0000u) | fp.word();
        p.at(test); flags.logic((g[eax] >> 8u) & 0x41u, 1);
        p.at(branch);
        return !flags.zf;
    };
    const auto negate = [&] {
        p.at(0x32e8a3u); fp.st(0) = -fp.st(0); fp.status &= ~0x200u;
    };
    const auto infinity = [&] { load_double(p, 0x32e861u, 0x46e618u, read64); p.at(0x32e867u); };
    const auto negative_infinity = [&] { load_double(p, 0x32e89du, 0x46e618u, read64); negate(); };
    if (flags.zf) {
        load_sign(0x32e88bu, 0x32e88eu, 0x32e890u);
        if (read_sign(0x32e896u, 0x32e898u, 0x32e89bu)) negative_infinity();
        else infinity();
    } else {
        p.at(0x32e823u); flags.minus(g[eax], 0x400u, 4);
        p.at(0x32e828u);
        if (flags.zf) {
            load_sign(0x32e871u, 0x32e874u, 0x32e876u);
            if (read_sign(0x32e87cu, 0x32e87eu, 0x32e881u)) negative_infinity();
            else {
                load_double(p, 0x32e883u, 0x46e628u, read64);
                p.at(0x32e889u);
            }
        } else {
            p.at(0x32e82au); flags.minus(g[eax], 0x800u, 4);
            p.at(0x32e82fu);
            if (flags.zf) {
                load_sign(0x32e84fu, 0x32e852u, 0x32e854u);
                if (read_sign(0x32e85au, 0x32e85cu, 0x32e85fu)) {
                    load_double(p, 0x32e869u, 0x46e628u, read64);
                    p.at(0x32e86fu);
                    negate();
                } else infinity();
            } else {
                p.at(0x32e831u); flags.minus(g[eax], g[ecx], 4);
                p.at(0x32e833u);
                if (!flags.zf) return;
                load_sign(0x32e835u, 0x32e838u, 0x32e83au);
                load_double(p, 0x32e840u, 0x46e628u, read64);
                if (read_sign(0x32e846u, 0x32e848u, 0x32e84bu)) {
                    p.at(0x32e84du);
                    negate();
                }
            }
        }
    }
    spill_double(p, 0x32e8a5u, g[ecx], spill);
}

template<class Frame, class Read64, class Spill, class Split>
void underflow_result(Frame &p, Read64 read64, Spill spill, Split split) {
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &fp = p.s.fp;
    p.at(0x32e8c1u); g[esi] = flags.logic(0, 4);
    p.at(0x32e8c3u); flags.logic(g[eax] & 0x10u, 1);
    p.at(0x32e8c5u);
    if (!flags.zf) { p.at(0x32e8c7u); g[esi] = g[ebx]; }
    load_double(p, 0x32e8c9u, 0x46a0f0u, read64);
    p.push(0x32e8cfu, g[edi]);
    g[edi] = p.read(0x32e8d0u, g[ebp] + 0xcu, 4);
    load_double(p, 0x32e8d3u, g[edi], read64);
    p.at(0x32e8d5u); compare_unordered_pair(fp);
    p.at(0x32e8d7u); g[eax] = (g[eax] & 0xffff0000u) | fp.word();
    p.at(0x32e8d9u); flags.logic((g[eax] >> 8u) & 0x44u, 1);
    p.at(0x32e8dcu);
    if (!flags.pf) {
        p.at(0x32e96au); g[esi] = g[ebx];
        return;
    }

    load_double(p, 0x32e8e2u, g[edi], read64);
    p.at(0x32e8e4u); g[eax] = g[ebp] - 8u;
    p.push(0x32e8e7u, g[eax]);
    p.push(0x32e8e8u, g[ecx]);
    p.push(0x32e8e9u, g[ecx]);
    spill_double(p, 0x32e8eau, g[esp], spill);
    p.call(0x32e8edu, 0x32e8f2u, 0x32ec1eu, split);
    g[ecx] = p.read(0x32e8f2u, g[ebp] - 8u, 4);
    const auto fraction = g[ebp] - 0x10u;
    p.at(0x32e8f5u);
    physics_step_detail::w(p.s.memory, p.s.observe, 0x32e8f5u, fraction, 8, spill(fp.st(0), fp.status));
    p.at(0x32e8f8u); g[ecx] = flags.plus(g[ecx], 0xfffffa00u, 4);
    p.at(0x32e8feu); g[esp] = flags.plus(g[esp], 0xcu, 4);
    p.at(0x32e901u); flags.minus(g[ecx], 0xfffffbceu, 4);
    p.at(0x32e907u);
    if (flags.sf != flags.of) {
        p.at(0x32e909u);
        fp.st(0) = physics_step_detail::mul(fp.st(0),
            static_cast<long double>(std::bit_cast<double>(read64(p.s.memory, 0x46a0f0u))));
        p.at(0x32e90fu); g[esi] = g[ebx];
        p.at(0x32e911u);
    } else {
        p.at(0x32e913u);
        fp.comparison(static_cast<long double>(std::bit_cast<double>(read64(p.s.memory, 0x46a0f0u))), 1);
        p.at(0x32e919u); g[eax] = (g[eax] & 0xffff0000u) | fp.word();
        p.at(0x32e91bu); flags.logic((g[eax] >> 8u) & 5u, 1);
        p.at(0x32e91eu);
        if (flags.pf) { p.at(0x32e924u); g[edx] = flags.logic(0, 4); }
        else {
            p.at(0x32e920u); g[edx] = g[ebx];
            p.at(0x32e922u);
        }
        p.at(0x32e926u); g[eax] = flags.logic(0, 4);
        g[eax] = p.read(0x32e928u, fraction + 6u, 1);
        p.at(0x32e92bu); g[eax] = flags.logic(g[eax] & 0xfu, 4);
        p.at(0x32e92eu); g[eax] = flags.logic(g[eax] | 0x10u, 4);
        p.store(0x32e931u, fraction + 6u, 2, g[eax] & 0xffffu);
        p.at(0x32e935u); g[eax] = 0xfffffc03u;
        p.at(0x32e93au); flags.minus(g[ecx], g[eax], 4);
        p.at(0x32e93cu);
        if (flags.sf != flags.of) {
            p.at(0x32e93eu); g[eax] = flags.minus(g[eax], g[ecx], 4);
            do {
                flags.logic(p.read(0x32e940u, fraction, 1) & g[ebx], 1);
                p.at(0x32e943u);
                if (!flags.zf) {
                    p.at(0x32e945u); flags.logic(g[esi], 4);
                    p.at(0x32e947u);
                    if (flags.zf) { p.at(0x32e949u); g[esi] = g[ebx]; }
                }
                modify(p, 0x32e94bu, fraction, 4, [&](auto value) { return flags.right(value, 1, 4, false); });
                flags.logic(p.read(0x32e94eu, fraction + 4u, 1) & g[ebx], 1);
                p.at(0x32e951u);
                if (!flags.zf)
                    modify(p, 0x32e953u, fraction + 3u, 1, [&](auto value) { return flags.logic(value | 0x80u, 1); });
                modify(p, 0x32e957u, fraction + 4u, 4, [&](auto value) { return flags.right(value, 1, 4, false); });
                p.at(0x32e95au); g[eax] = flags.increment(g[eax], 4, true);
                p.at(0x32e95bu);
            } while (!flags.zf);
        }
        p.at(0x32e95du); flags.logic(g[edx], 4);
        load_double(p, 0x32e95fu, fraction, read64);
        p.at(0x32e962u);
        if (!flags.zf) { p.at(0x32e964u); fp.st(0) = -fp.st(0); fp.status &= ~0x200u; }
    }
    spill_double(p, 0x32e966u, g[edi], spill);
    p.at(0x32e968u);
}

template<bool Literal, class State, class Read64, class Spill, class GenerateStatus, class Split>
void mask_exceptions(State &state, Read64 read64, Spill spill, GenerateStatus generate, Split split) {
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(0x32e7b5u, g[ebp]);
    p.at(0x32e7b6u); g[ebp] = g[esp];
    p.at(0x32e7b8u); g[esp] = flags.minus(g[esp], 0x10u, 4);
    g[eax] = p.read(0x32e7bbu, g[ebp] + 8u, 4);
    p.push(0x32e7beu, g[ebx]);
    p.push(0x32e7bfu, g[esi]);
    p.at(0x32e7c0u); g[ebx] = flags.logic(0, 4);
    p.at(0x32e7c2u); g[esi] = g[eax];
    p.at(0x32e7c4u); g[esi] = flags.logic(g[esi] & 0x1fu, 4);
    p.at(0x32e7c7u); g[ebx] = flags.increment(g[ebx], 4, false);
    p.at(0x32e7c8u); flags.logic(g[eax] & 8u, 1);
    p.store(0x32e7cau, g[ebp] - 4u, 4, g[esi]);
    const auto test_argument = [&](std::uint32_t test, std::uint32_t branch, unsigned mask) {
        flags.logic(p.read(test, g[ebp] + 0x10u, 1) & mask, 1);
        p.at(branch);
        return !flags.zf;
    };
    const auto test_mask = [&](std::uint32_t test, std::uint32_t branch, unsigned mask) {
        p.at(test); flags.logic(g[eax] & mask, 1);
        p.at(branch);
        return !flags.zf;
    };
    const auto raise_masked = [&](std::uint32_t push, std::uint32_t call, std::uint32_t resume, unsigned mask) {
        p.push(push, mask);
        p.call(call, resume, 0x32ed0du, generate);
    };
    p.at(0x32e7cdu);
    if (!flags.zf && test_argument(0x32e7cfu, 0x32e7d2u, g[ebx])) {
        raise_masked(0x32e7d4u, 0x32e7d5u, 0x32e7dau, g[ebx]);
        g[ecx] = p.pop(0x32e7dau);
        p.at(0x32e7dbu); g[esi] = flags.logic(g[esi] & ~8u, 4);
        p.at(0x32e7deu);
    } else if (test_mask(0x32e7e3u, 0x32e7e5u, 4u) && test_argument(0x32e7e7u, 0x32e7ebu, 4u)) {
        raise_masked(0x32e7edu, 0x32e7efu, 0x32e7f4u, 4u);
        g[ecx] = p.pop(0x32e7f4u);
        p.at(0x32e7f5u); g[esi] = flags.logic(g[esi] & ~4u, 4);
        p.at(0x32e7f8u);
    } else if (test_mask(0x32e7fdu, 0x32e7ffu, g[ebx]) && test_argument(0x32e805u, 0x32e809u, 8u)) {
        raise_masked(0x32e80fu, 0x32e811u, 0x32e816u, 8u);
        overflow_result(p, read64, spill);
        p.at(0x32e8a7u); g[esi] = flags.logic(g[esi] & ~1u, 4);
        p.at(0x32e8aau);
    } else if (test_mask(0x32e8afu, 0x32e8b1u, 2u) && test_argument(0x32e8b7u, 0x32e8bbu, 0x10u)) {
        underflow_result(p, read64, spill, split);
        p.at(0x32e96cu); flags.logic(g[esi], 4);
        g[edi] = p.pop(0x32e96eu);
        p.at(0x32e96fu);
        if (!flags.zf) {
            raise_masked(0x32e971u, 0x32e973u, 0x32e978u, 0x10u);
            g[ecx] = p.pop(0x32e978u);
        }
        modify(p, 0x32e979u, g[ebp] - 4u, 4, [&](auto value) { return flags.logic(value & ~2u, 4); });
        g[esi] = p.read(0x32e97du, g[ebp] - 4u, 4);
    }
    flags.logic(p.read(0x32e980u, g[ebp] + 8u, 1) & 0x10u, 1);
    p.at(0x32e984u);
    if (!flags.zf && test_argument(0x32e986u, 0x32e98au, 0x20u)) {
        raise_masked(0x32e98cu, 0x32e98eu, 0x32e993u, 0x20u);
        g[ecx] = p.pop(0x32e993u);
        p.at(0x32e994u); g[esi] = flags.logic(g[esi] & ~0x10u, 4);
    }
    p.at(0x32e997u); g[eax] = flags.logic(0, 4);
    p.at(0x32e999u); flags.logic(g[esi], 4);
    g[esi] = p.pop(0x32e99bu);
    p.at(0x32e99cu); g[eax] = (g[eax] & 0xffffff00u) | unsigned(flags.zf);
    g[ebx] = p.pop(0x32e99fu);
    p.at(0x32e9a0u); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(0x32e9a1u, 0);
}
} // namespace halo2::native_tu15_crt_exception
