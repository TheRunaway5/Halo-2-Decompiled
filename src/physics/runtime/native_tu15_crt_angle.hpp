#pragma once

#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/physics_solver_internal.hpp"

namespace halo2::native_tu15_crt_angle {
using namespace native_object_tick_detail::boundary;

template<bool LiteralCallbacks, class State, class Exponent, class Evaluate, class SpillDouble>
void angle(State &state, Exponent exponent, Evaluate evaluate, SpillDouble spill_double) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;

    // Classify the rounded argument while the unrounded input stays in ST0.
    p.at(0x32ccd8u); g[esp] = p.flags.minus(g[esp], 0xcu, 4);
    p.at(0x32ccdbu);
    const auto argument = spill_double(state);
    physics_step_detail::w(state.memory, state.observe, 0x32ccdbu, g[esp], 8, argument);
    p.call(0x32ccdeu, 0x32cce3u, 0x33210cu, exponent);
    p.call(0x32cce3u, 0x32cce8u, 0x32ccf5u, evaluate);
    p.at(0x32cce8u); g[esp] = p.flags.plus(g[esp], 0xcu, 4);
    p.ret(0x32ccebu, 0u);
}

template<bool TrackX87Status, class Stack, class At>
void interior(Stack &fp, At at) {
    using physics_step_detail::add;
    using physics_step_detail::mul;
    using physics_step_detail::sub;
    const auto clear_c1 = [&] {
        if constexpr (TrackX87Status) fp.status &= ~0x200u;
    };
    // acos(x) = atan2(sqrt((1 + x) * (1 - x)), x).
    at(0x32cd10u); fp.push(1.L); clear_c1();
    at(0x32cd12u); fp.st(0) = add(fp.st(0), fp.st(1));
    at(0x32cd14u); fp.push(1.L); clear_c1();
    at(0x32cd16u); fp.st(0) = sub(fp.st(0), fp.st(2));
    at(0x32cd18u); fp.st(1) = mul(fp.st(1), fp.st(0)); fp.pop();
    at(0x32cd1au); fp.st(0) = physics_solver_detail::root(fp.st(0));
    at(0x32cd1cu); std::swap(fp.st(0), fp.st(1)); clear_c1();
    at(0x32cd1eu); fp.st(1) = native_tu15_x87::fpatan(fp.st(1), fp.st(0), fp.status); fp.pop();
}

template<bool LiteralCallbacks, bool TrackX87Status, class State, class Route,
         class ControlWord, class Pi, class LoadExtended>
void evaluate(State &state, Route route, ControlWord control_word, Pi pi, LoadExtended load_extended) {
    using physics_step_detail::add;
    using physics_step_detail::mul;
    using physics_step_detail::sub;

    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &fp = state.fp;
    const auto clear_c1 = [&] {
        if constexpr (TrackX87Status) fp.status &= ~0x200u;
    };
    const auto finish_angle = [&] {
        flags.minus(p.read(0x32cd20u, 0x48d4f4u, 4), 0u, 4);
        p.at(0x32cd27u);
        if (!flags.zf) {
            route(state, 0x332122u, 0x32cd27u, true);
            return;
        }
        p.at(0x32cd2du); g[edx] = 0xdu;
        p.at(0x32cd32u); g[ecx] = 0x46e514u;
        p.at(0x32cd38u); route(state, 0x33212fu, 0x32cd38u, true);
    };

    p.push(0x32ccf5u, g[edx]);
    p.at(0x32ccf6u); asm volatile("fwait");
    p.at(0x32ccf7u);
    const auto saved_control = control_word();
    physics_step_detail::w(state.memory, state.observe, 0x32ccf7u, g[esp], 2, saved_control);
    p.at(0x32ccfau);
    bool nan = false;
    if (flags.zf) {
        p.at(0x32cd69u); flags.logic(g[eax] & 0xfffffu, 4);
        p.at(0x32cd6eu);
        nan = !flags.zf;
        if (!nan) {
            flags.minus(p.read(0x32cd70u, g[esp] + 8u, 4), 0u, 4);
            p.at(0x32cd75u);
            nan = !flags.zf;
        }
    } else {
        flags.minus(p.read(0x32ccfcu, g[esp], 2), 0x27fu, 2);
        p.at(0x32cd02u);
        if (!flags.zf) {
            p.push(0x32cd04u, 0x32cd09u);
            route(state, 0x332099u, 0x32cd04u, false);
        }
        p.at(0x32cd09u); flags.minus(g[eax], 0x3ff00000u, 4);
        p.at(0x32cd0eu);
        if (flags.cf) {
            interior<TrackX87Status>(fp,[&](std::uint32_t site) { p.at(site); });
            finish_angle();
            return;
        }
        p.at(0x32cd3du);
        if (flags.cf || flags.zf) {
            g[eax] = p.read(0x32cd3fu, g[esp] + 0xcu, 4);
            p.at(0x32cd43u); g[ecx] = g[eax];
            p.at(0x32cd45u); g[eax] = flags.logic(g[eax] & 0xfffffu, 4);
            g[eax] = flags.logic(g[eax] | p.read(0x32cd4au, g[esp] + 8u, 4), 4);
            p.at(0x32cd4eu);
            if (flags.zf) {
                // The exact endpoints return pi or zero according to the sign.
                p.at(0x32cd50u); g[ecx] = flags.logic(g[ecx] & 0x80000000u, 4);
                p.at(0x32cd56u); (void)fp.st(0); clear_c1(); fp.pop();
                p.at(0x32cd58u);
                if (flags.zf) {
                    p.at(0x32cd5eu); fp.push(0.L); clear_c1();
                    p.at(0x32cd60u);
                } else {
                    p.at(0x32cd5au); fp.push(pi()); fp.status &= ~0x200u;
                    p.at(0x32cd5cu);
                }
                finish_angle();
                return;
            }
        }
    }

    if (nan) {
        p.push(0x32cd62u, 0x32cd67u);
        route(state, 0x3320b0u, 0x32cd62u, false);
        p.at(0x32cd67u);
    } else {
        p.at(0x32cd77u); (void)fp.st(0); clear_c1(); fp.pop();
        p.at(0x32cd79u); fp.push(load_extended(state.memory, 0x46ec98u)); clear_c1();
        p.at(0x32cd7fu); g[eax] = 1u;
    }

    flags.minus(p.read(0x32cd84u, 0x48d4f4u, 4), 0u, 4);
    p.at(0x32cd8bu);
    if (!flags.zf) {
        route(state, 0x332122u, 0x32cd8bu, true);
        return;
    }
    p.at(0x32cd91u); g[edx] = 0xdu;
    p.at(0x32cd96u); g[ecx] = 0x46e514u;
    p.push(0x32cd9cu, 0x32cda1u);
    route(state, 0x332047u, 0x32cd9cu, false);
    g[edx] = p.pop(0x32cda1u);
    p.ret(0x32cda2u, 0u);
}

template<bool LiteralCallbacks, bool BinaryOperation = false, class State, class SpillDouble,
         class ReadDouble, class LoadControl, class Route>
void report_exception(State &state, SpillDouble spill_double, ReadDouble read_double,
                      LoadControl load_control, Route route) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &fp = state.fp;
    constexpr auto entry = BinaryOperation ? 0x332030u : 0x332047u;
    p.push(entry, g[ebp]);
    p.at(entry + 1u); g[ebp] = g[esp];
    p.at(entry + 3u); g[esp] = p.flags.plus(g[esp], 0xffffffe0u, 4);
    p.store(entry + 6u, g[ebp] - 0x20u, 4, g[eax]);
    if constexpr (BinaryOperation) {
        g[eax] = p.read(0x332039u, g[ebp] + 0x18u, 4);
        p.store(0x33203cu, g[ebp] - 0x10u, 4, g[eax]);
        g[eax] = p.read(0x33203fu, g[ebp] + 0x1cu, 4);
        p.store(0x332042u, g[ebp] - 0xcu, 4, g[eax]);
        p.at(0x332045u);
    }
    p.at(0x332050u);
    if constexpr (BinaryOperation) {
        std::uint16_t store_status = fp.status;
        const auto result = native_tu15_x87::double_spill(fp.st(0), store_status);
        physics_step_detail::w(state.memory, state.observe, 0x332050u, g[ebp] - 8u, 8, result);
        fp.status = store_status;
    } else {
        const auto result = spill_double(fp.st(0));
        physics_step_detail::w(state.memory, state.observe, 0x332050u, g[ebp] - 8u, 8, result);
    }
    fp.pop();
    p.store(0x332053u, g[ebp] - 0x1cu, 4, g[ecx]);
    g[eax] = p.read(0x332056u, g[ebp] + 0x10u, 4);
    g[ecx] = p.read(0x332059u, g[ebp] + 0x14u, 4);
    p.store(0x33205cu, g[ebp] - 0x18u, 4, g[eax]);
    p.store(0x33205fu, g[ebp] - 0x14u, 4, g[ecx]);
    p.at(0x332062u); g[eax] = g[ebp] + 8u;
    p.at(0x332065u); g[ecx] = g[ebp] - 0x20u;
    p.push(0x332068u, g[eax]);
    p.push(0x332069u, g[ecx]);
    p.push(0x33206au, g[edx]);
    p.push(0x33206bu, 0x332070u);
    route(state, 0x3334f0u, 0x33206bu, false);
    p.at(0x332070u); g[esp] = p.flags.plus(g[esp], 0xcu, 4);
    p.at(0x332073u); fp.push(static_cast<long double>(std::bit_cast<double>(read_double(state.memory, g[ebp] - 8u))));
    p.flags.minus(p.read(0x332076u, g[ebp] + 8u, 2), 0x27fu, 2);
    p.at(0x33207cu);
    if (!p.flags.zf)
        load_control(std::uint16_t(p.read(0x33207eu, g[ebp] + 8u, 2)));
    p.at(0x332081u); g[esp] = g[ebp]; g[ebp] = state.pop();
    p.ret(0x332082u, 0u);
}

template<bool LiteralCallbacks, class State, class LoadControl>
void mask_control(State &state, LoadControl load_control) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[edx] = p.read(0x332099u, g[esp] + 4u, 4);
    p.at(0x33209du); g[edx] = p.flags.logic(g[edx] & 0x300u, 4);
    p.at(0x3320a3u); g[edx] = p.flags.logic(g[edx] | 0x7fu, 4);
    p.store(0x3320a6u, g[esp] + 6u, 2, g[edx] & 0xffffu);
    load_control(std::uint16_t(p.read(0x3320abu, g[esp] + 6u, 2)));
    p.ret(0x3320afu, 0u);
}

template<bool LiteralCallbacks, class State, class ReadDouble>
void quiet_nan(State &state, ReadDouble read_double) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.at(0x3320b0u); p.flags.logic(g[eax] & 0x80000u, 4);
    p.at(0x3320b5u);
    if (!p.flags.zf) {
        p.at(0x3320b7u); g[eax] = 7u;
        p.ret(0x3320bcu, 0u);
        return;
    }
    p.at(0x3320bdu);
    const auto operand = static_cast<long double>(std::bit_cast<double>(read_double(state.memory, 0x4202b4u)));
    state.fp.st(0) = physics_step_detail::add(state.fp.st(0), operand);
    p.at(0x3320c3u); g[eax] = 1u;
    p.ret(0x3320c8u, 0u);
}

template<bool LiteralCallbacks, class State, class LoadControl>
void restore_control(State &state, LoadControl load_control) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.flags.minus(p.read(0x332122u, g[esp], 2), 0x27fu, 2);
    p.at(0x332128u);
    if (!p.flags.zf)
        load_control(std::uint16_t(p.read(0x33212au, g[esp], 2)));
    g[edx] = p.pop(0x33212du);
    p.ret(0x33212eu, 0u);
}

template<bool LiteralCallbacks, class State, class LoadControl, class Route>
void check_precision(State &state, LoadControl load_control, Route route) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto set_ax = [&](std::uint32_t value) {
        g[eax] = (g[eax] & 0xffff0000u) | (value & 0xffffu);
    };
    set_ax(p.read(0x33212fu, g[esp], 2));
    p.at(0x332133u); flags.minus(g[eax] & 0xffffu, 0x27fu, 2);
    p.at(0x332137u);
    if (!flags.zf) {
        p.at(0x332139u); set_ax(flags.logic(g[eax] & 0x20u, 2));
        p.at(0x33213du);
        if (!flags.zf) {
            p.at(0x33213fu); asm volatile("fwait");
            p.at(0x332140u); set_ax(state.fp.word());
            p.at(0x332142u); set_ax(flags.logic(g[eax] & 0x20u, 2));
            p.at(0x332146u);
            if (!flags.zf) {
                p.at(0x332148u); g[eax] = 8u;
                p.push(0x33214du, 0x332152u);
                route(state, 0x332047u, 0x33214du, false);
                g[edx] = p.pop(0x332152u);
                p.ret(0x332153u, 0u);
                return;
            }
        }
        load_control(std::uint16_t(p.read(0x332154u, g[esp], 2)));
    }
    g[edx] = p.pop(0x332157u);
    p.ret(0x332158u, 0u);
}
} // namespace halo2::native_tu15_crt_angle
