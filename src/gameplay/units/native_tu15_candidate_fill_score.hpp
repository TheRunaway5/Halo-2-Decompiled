#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_candidate_fill_score {
using namespace native_object_tick_detail::boundary;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::scalar_bits;

inline std::uint32_t low_scalar(__m128 value) {
    return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}

template<bool LiteralCallbacks, class State, class Unit, class Marker,
         class DefaultMarker, class Route, class Spill>
void fill(State &state, Unit unit, Marker marker, DefaultMarker default_marker, Route route, Spill spill) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto scalar = [&](auto pc, auto address) { return scalar_bits(p.read(pc, address, 4)); };
    const auto angle_result = [&](std::uint32_t call) {
        p.call_routed(route, call, call + 5u, 0x32ccd8u);
        g[edi] = p.pop(call + 5u);
        g[ebp] = p.pop(call + 6u);
        p.at(call + 7u);
        const auto angle = spill(state.fp.st(0), state.fp.status);
        physics_step_detail::w(state.memory, state.observe, call + 7u, g[esi] + 0x48u, 4, angle);
        state.fp.pop();
        p.at(call + 10u); set_low_byte(g[eax], 1u);
        g[ebx] = p.pop(call + 12u);
        p.at(call + 13u); g[esp] = flags.plus(g[esp], 0x10u, 4);
        p.ret(call + 16u, 20u);
    };

    p.at(0x1aea30u); g[esp] = flags.minus(g[esp], 0x10u, 4);
    p.at(0x1aea33u); x[0] = _mm_setzero_ps();
    p.push(0x1aea36u, g[ebx]);
    p.push(0x1aea37u, g[ebp]);
    g[ebp] = p.read(0x1aea38u, g[esp] + 0x20u, 4);
    p.push(0x1aea3cu, g[edi]);
    p.at(0x1aea3du); g[edi] = g[eax];
    p.at(0x1aea3fu); g[ebx] = g[ecx];
    g[ecx] = p.read(0x1aea41u, 0x4ecbd0u, 4);
    g[ecx] = p.read(0x1aea47u, g[ecx] + 0x44u, 4);
    p.at(0x1aea4au); g[eax] = g[edx];
    p.at(0x1aea4cu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
    p.at(0x1aea51u); p.compare32(g[ebp], 0xffffffffu);
    p.at(0x1aea54u); g[eax] *= 3u;
    g[ecx] = p.read(0x1aea57u, g[ecx] + 4u * g[eax] + 8u, 4);
    p.store(0x1aea5bu, g[esp] + 0xcu, 4, g[ecx]);
    p.store(0x1aea5fu, g[esp] + 0x24u, 1, 0u);
    p.store(0x1aea64u, g[esi], 4, g[edx]);
    p.store(0x1aea66u, g[esi] + 4u, 4, g[ebp]);
    p.store(0x1aea69u, g[esi] + 0x5cu, 4, low_scalar(x[0]));
    p.store(0x1aea6eu, g[esi] + 0x58u, 4, 0u);
    p.at(0x1aea75u);
    if (flags.zf) {
        // A candidate at the unit's base uses its authored type and definition.
        set_low_byte(g[ecx], p.read(0x1aea7bu, g[ecx] + 0xaau, 1));
        p.at(0x1aea81u); g[eax] = 1u;
        p.at(0x1aea86u); g[eax] = flags.shift(g[eax], g[ecx] & 0xffu, 4);
        p.at(0x1aea88u); p.test8(g[eax] & 1u);
        p.at(0x1aea8au);
        if (flags.zf) {
            set_low_byte(g[eax], p.read(0x1aecbdu, g[esp] + 0x24u, 1));
            g[edi] = p.pop(0x1aecc1u);
            g[ebp] = p.pop(0x1aecc2u);
            g[ebx] = p.pop(0x1aecc3u);
            p.at(0x1aecc4u); g[esp] = flags.plus(g[esp], 0x10u, 4);
            p.ret(0x1aecc7u, 20u);
            return;
        }
        g[ebx] = p.read(0x1aea90u, g[esp] + 0x30u, 4);
        g[edi] = p.read(0x1aea94u, g[esp] + 0x2cu, 4);
        p.at(0x1aea98u); g[ebp] = g[esi] + 8u;
        p.push(0x1aea9bu, g[ebp]);
        p.push(0x1aea9cu, g[ebx]);
        p.push(0x1aea9du, g[edi]);
        p.at(0x1aea9eu); g[ecx] = g[edx];
        p.call(0x1aeaa0u, 0x1aeaa5u, 0x1aeed0u, unit);
        p.at(0x1aeaa5u); p.test8(g[eax]);
        p.at(0x1aeaa7u);
        if (flags.zf) {
            g[edi] = p.pop(0x1aeccau);
            g[ebp] = p.pop(0x1aeccbu);
            p.at(0x1aecccu); set_low_byte(g[eax], flags.logic(0u, 1));
            g[ebx] = p.pop(0x1aecceu);
            p.at(0x1aeccfu); g[esp] = flags.plus(g[esp], 0x10u, 4);
            p.ret(0x1aecd2u, 20u);
            return;
        }
        g[ecx] = p.read(0x1aeaadu, g[esp] + 0xcu, 4);
        g[edx] = p.read(0x1aeab1u, g[ecx], 4);
        g[eax] = p.read(0x1aeab3u, 0x4f0414u, 4);
        p.at(0x1aeab8u); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
        p.at(0x1aeabeu); g[edx] = flags.shift(g[edx], 4u, 4);
        g[eax] = p.read(0x1aeac1u, g[eax] + g[edx] + 8u, 4);
        p.test8(p.read(0x1aeac5u, g[eax] + 0x240u, 1) & 1u);
        g[edx] = p.read(0x1aeaccu, g[esi] + 0x58u, 4);
        p.at(0x1aeacfu);
        if (flags.zf) {
            p.at(0x1aead6u); g[edx] = flags.logic(g[edx] & ~1u, 4);
        } else {
            p.at(0x1aead1u); g[edx] = flags.logic(g[edx] | 1u, 4);
            p.at(0x1aead4u);
        }
        p.store(0x1aead9u, g[esi] + 0x58u, 4, g[edx]);
        p.test8(p.read(0x1aeadcu, g[eax] + 0x240u, 1) & 6u);
        g[edx] = p.read(0x1aeae3u, g[esi] + 0x58u, 4);
        p.at(0x1aeae6u);
        if (flags.zf) {
            p.at(0x1aeae8u); g[edx] = flags.logic(g[edx] & ~2u, 4);
            p.at(0x1aeaebu);
        } else {
            p.at(0x1aeaedu); g[edx] = flags.logic(g[edx] | 2u, 4);
        }
        p.at(0x1aeaf0u); x[0] = _mm_setzero_ps();
        p.store(0x1aeaf3u, g[esi] + 0x58u, 4, g[edx]);
        g[edx] = p.read(0x1aeaf6u, g[eax] + 0x244u, 4);
        p.store(0x1aeafcu, g[esi] + 0x5cu, 4, g[edx]);
        g[eax] = p.read(0x1aeaffu, g[ecx] + 0x3cu, 4);
        p.store(0x1aeb02u, g[esi] + 0x14u, 4, g[eax]);
        p.store(0x1aeb05u, g[esi] + 0x24u, 4, low_scalar(x[0]));
        p.at(0x1aeb0au);
    } else {
        // The marker route either uses a supplied transform or builds one.
        g[eax] = p.read(0x1aeb0fu, g[esp] + 0x28u, 4);
        p.at(0x1aeb13u); g[eax] = flags.plus(g[eax], 0x28u, 4);
        p.at(0x1aeb16u); p.test32(g[edi]);
        p.at(0x1aeb18u); g[ebp] = g[esi] + 8u;
        p.at(0x1aeb1bu);
        if (flags.zf) {
            g[edx] = p.read(0x1aeb66u, g[ebx] + 4u, 4);
            p.push(0x1aeb69u, g[edx]);
            g[edx] = p.read(0x1aeb6au, g[esp] + 0x30u, 4);
            p.push(0x1aeb6eu, g[eax]);
            g[eax] = p.read(0x1aeb6fu, g[esp] + 0x38u, 4);
            p.at(0x1aeb73u); g[ecx] = g[ebp];
            p.call(0x1aeb75u, 0x1aeb7au, 0x1af1a0u, default_marker);
        } else {
            x[0] = scalar(0x1aeb1du, g[edi] + 0x28u);
            x[0] = ordered_difference_ss(x[0], scalar(0x1aeb22u, g[eax]));
            g[ecx] = p.read(0x1aeb26u, g[ebx] + 4u, 4);
            p.store(0x1aeb29u, g[esp] + 0x10u, 4, low_scalar(x[0]));
            x[0] = scalar(0x1aeb2fu, g[edi] + 0x2cu);
            x[0] = ordered_difference_ss(x[0], scalar(0x1aeb34u, g[eax] + 4u));
            p.store(0x1aeb39u, g[esp] + 0x14u, 4, low_scalar(x[0]));
            x[0] = scalar(0x1aeb3fu, g[edi] + 0x30u);
            x[0] = ordered_difference_ss(x[0], scalar(0x1aeb44u, g[eax] + 8u));
            g[edi] = p.read(0x1aeb49u, g[esp] + 0x2cu, 4);
            p.push(0x1aeb4du, g[ecx]);
            p.push(0x1aeb4eu, g[eax]);
            g[eax] = p.read(0x1aeb4fu, g[esp] + 0x38u, 4);
            p.at(0x1aeb53u); g[edx] = g[ebp];
            p.at(0x1aeb55u); g[ecx] = g[esp] + 0x18u;
            p.store(0x1aeb59u, g[esp] + 0x20u, 4, low_scalar(x[0]));
            p.call(0x1aeb5fu, 0x1aeb64u, 0x1aef30u, marker);
            p.at(0x1aeb64u);
        }
        p.test8(p.read(0x1aeb7au, g[ebx] + 0x14u, 1) & 1u);
        g[eax] = p.read(0x1aeb7eu, g[esi] + 0x58u, 4);
        p.at(0x1aeb81u);
        if (flags.zf) {
            p.at(0x1aeb88u); g[eax] = flags.logic(g[eax] & ~1u, 4);
        } else {
            p.at(0x1aeb83u); g[eax] = flags.logic(g[eax] | 1u, 4);
            p.at(0x1aeb86u);
        }
        p.store(0x1aeb8bu, g[esi] + 0x58u, 4, g[eax]);
        p.test8(p.read(0x1aeb8eu, g[ebx] + 0x14u, 1) & 0x12u);
        g[eax] = p.read(0x1aeb92u, g[esi] + 0x58u, 4);
        p.at(0x1aeb95u);
        if (flags.zf) {
            p.at(0x1aeb97u); g[eax] = flags.logic(g[eax] & ~2u, 4);
            p.at(0x1aeb9au);
        } else {
            p.at(0x1aeb9cu); g[eax] = flags.logic(g[eax] | 2u, 4);
        }
        g[edi] = p.read(0x1aeb9fu, g[esp] + 0x2cu, 4);
        p.store(0x1aeba3u, g[esi] + 0x58u, 4, g[eax]);
        g[ecx] = p.read(0x1aeba6u, g[ebx] + 0x18u, 4);
        p.store(0x1aeba9u, g[esi] + 0x5cu, 4, g[ecx]);
        g[edx] = p.read(0x1aebacu, g[ebx] + 4u, 4);
        g[ecx] = p.read(0x1aebafu, g[esp] + 0x28u, 4);
        p.store(0x1aebb3u, g[esi] + 0x14u, 4, g[edx]);
        g[eax] = p.read(0x1aebb6u, g[ebx] + 8u, 4);
        g[ebx] = p.read(0x1aebb9u, g[esp] + 0x30u, 4);
        p.at(0x1aebbdu); g[ecx] = flags.plus(g[ecx], 4u, 4);
        p.store(0x1aebc0u, g[esi] + 0x24u, 4, g[eax]);
        g[eax] = p.read(0x1aebc3u, g[ecx], 4);
        p.at(0x1aebc5u); g[edx] = g[esi] + 0x18u;
        p.store(0x1aebc8u, g[edx], 4, g[eax]);
        g[eax] = p.read(0x1aebcau, g[ecx] + 4u, 4);
        p.store(0x1aebcdu, g[edx] + 4u, 4, g[eax]);
        g[ecx] = p.read(0x1aebd0u, g[ecx] + 8u, 4);
        p.store(0x1aebd3u, g[edx] + 8u, 4, g[ecx]);
    }

    // Build and normalize the direction from the query point to the candidate.
    x[0] = scalar(0x1aebd6u, g[ebp]);
    x[0] = ordered_difference_ss(x[0], scalar(0x1aebdbu, g[edi]));
    p.store(0x1aebdfu, g[esi] + 0x2cu, 4, low_scalar(x[0]));
    x[0] = scalar(0x1aebe4u, g[ebp] + 4u);
    x[0] = ordered_difference_ss(x[0], scalar(0x1aebe9u, g[edi] + 4u));
    p.store(0x1aebeeu, g[esi] + 0x30u, 4, low_scalar(x[0]));
    x[0] = scalar(0x1aebf3u, g[ebp] + 8u);
    x[0] = ordered_difference_ss(x[0], scalar(0x1aebf8u, g[edi] + 8u));
    p.store(0x1aebfdu, g[esi] + 0x34u, 4, low_scalar(x[0]));
    g[eax] = p.read(0x1aec02u, g[esi] + 0x2cu, 4);
    g[ecx] = p.read(0x1aec05u, g[esi] + 0x30u, 4);
    p.at(0x1aec08u); g[edi] = g[esi] + 0x38u;
    p.at(0x1aec0bu); g[edx] = g[edi];
    p.store(0x1aec0du, g[edx], 4, g[eax]);
    g[eax] = p.read(0x1aec0fu, g[esi] + 0x34u, 4);
    p.store(0x1aec12u, g[edx] + 4u, 4, g[ecx]);
    p.store(0x1aec15u, g[edx] + 8u, 4, g[eax]);
    p.at(0x1aec18u); g[eax] = g[edi];
    p.call_routed(route, 0x1aec1au, 0x1aec1fu, 0x30bd0u);
    set_low_byte(g[ecx], p.read(0x1aec1fu, g[esp] + 0x20u, 1));
    p.store(0x1aec23u, g[esi] + 0x44u, 4, low_scalar(x[0]));
    p.store(0x1aec28u, g[esi] + 0x28u, 1, g[ecx] & 0xffu);

    // Dot product and bounds before the original arc-cosine call.
    x[0] = scalar(0x1aec2bu, g[edi] + 8u);
    x[0] = ordered_mul_ss(x[0], scalar(0x1aec30u, g[ebx] + 8u));
    x[1] = scalar(0x1aec35u, g[edi] + 4u);
    x[1] = ordered_mul_ss(x[1], scalar(0x1aec3au, g[ebx] + 4u));
    p.at(0x1aec3fu); x[0] = ordered_sum_ss(x[0], x[1]);
    x[1] = scalar(0x1aec43u, g[edi]);
    x[1] = ordered_mul_ss(x[1], scalar(0x1aec47u, g[ebx]));
    p.at(0x1aec4bu); x[0] = ordered_sum_ss(x[0], x[1]);
    x[1] = scalar(0x1aec4fu, 0x46a0dcu);
    p.at(0x1aec57u); flags.scalar_compare(x[1], x[0], false);
    p.at(0x1aec5au);
    bool spill_dot = true;
    if (flags.cf || flags.zf) {
        x[2] = scalar(0x1aec61u, 0x46a0d0u);
        p.at(0x1aec69u); flags.scalar_compare(x[0], x[2], false);
        p.at(0x1aec6cu);
        if (flags.cf || flags.zf) {
            p.at(0x1aec73u); flags.scalar_compare(x[1], x[0], false);
            p.at(0x1aec76u);
            if (!flags.cf && !flags.zf) {
                p.store(0x1aec78u, g[esp] + 0x20u, 4, low_scalar(x[1]));
                state.fp.push(physics_step_detail::ext(physics_step_detail::f(p.read(0x1aec7eu, g[esp] + 0x20u, 4))));
                angle_result(0x1aec82u);
                return;
            }
            p.at(0x1aec95u); flags.scalar_compare(x[0], x[2], false);
            p.store(0x1aec98u, g[esp] + 0x20u, 4, low_scalar(x[2]));
            p.at(0x1aec9eu); spill_dot = flags.cf || flags.zf;
        } else {
            p.at(0x1aec6eu); x[0] = x[2];
            p.at(0x1aec71u);
        }
    } else {
        p.at(0x1aec5cu); x[0] = x[1];
        p.at(0x1aec5fu);
    }
    if (spill_dot) p.store(0x1aeca0u, g[esp] + 0x20u, 4, low_scalar(x[0]));
    state.fp.push(physics_step_detail::ext(physics_step_detail::f(p.read(0x1aeca6u, g[esp] + 0x20u, 4))));
    angle_result(0x1aecaau);
}

template<bool LiteralCallbacks, class State, class Weight, class Route>
void score(State &state, Weight weight, Route route) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto scalar = [&](auto pc, auto address) { return scalar_bits(p.read(pc, address, 4)); };
    const auto test_comparison = [&](std::uint32_t save, std::uint32_t test) {
        p.at(save); state.set(eax, flags.bits() | 2u, 1, 8);
        p.at(test); p.test8((g[eax] >> 8u) & 0x44u);
    };
    const auto finish = [&](bool reject) {
        if (reject) {
            p.at(0x1aeebbu); set_low_byte(g[ebx], flags.logic(0u, 1));
        }
        p.at(0x1aeebdu); set_low_byte(g[eax], g[ebx]);
        g[ebx] = p.pop(0x1aeebfu);
        g[ecx] = p.pop(0x1aeec0u);
        p.ret(0x1aeec1u, 4u);
    };

    // An angular limit is present when the candidate's limit is positive.
    p.push(0x1aece0u, g[ecx]);
    x[0] = scalar(0x1aece1u, g[esi] + 0x24u);
    p.at(0x1aece6u); x[3] = _mm_setzero_ps();
    p.at(0x1aece9u); flags.scalar_compare(x[0], x[3], false);
    p.push(0x1aececu, g[ebx]);
    p.at(0x1aecedu); set_low_byte(g[ebx], 1u);
    p.at(0x1aecefu);
    if (!flags.cf && !flags.zf) {
        x[0] = scalar(0x1aecf5u, g[esi] + 0x20u);
        p.at(0x1aecfau); x[1] = x[3];
        x[1] = ordered_difference_ss(x[1], scalar(0x1aecfdu, g[esi] + 0x38u));
        p.at(0x1aed02u); x[2] = x[3];
        x[3] = ordered_difference_ss(x[3], scalar(0x1aed05u, g[esi] + 0x40u));
        x[2] = ordered_difference_ss(x[2], scalar(0x1aed0au, g[esi] + 0x3cu));
        p.at(0x1aed0fu); x[0] = ordered_mul_ss(x[0], x[3]);
        x[3] = scalar(0x1aed13u, g[esi] + 0x1cu);
        p.at(0x1aed18u); x[3] = ordered_mul_ss(x[3], x[2]);
        x[2] = scalar(0x1aed1cu, g[esi] + 0x18u);
        p.at(0x1aed21u); x[2] = ordered_mul_ss(x[2], x[1]);
        x[1] = scalar(0x1aed25u, 0x46a0dcu);
        p.at(0x1aed2du); x[0] = ordered_sum_ss(x[0], x[3]);
        p.at(0x1aed31u); x[0] = ordered_sum_ss(x[0], x[2]);
        p.at(0x1aed35u); flags.scalar_compare(x[1], x[0], false);
        p.at(0x1aed38u);
        bool spill_dot = true;
        if (flags.cf || flags.zf) {
            x[2] = scalar(0x1aed3fu, 0x46a0d0u);
            p.at(0x1aed47u); flags.scalar_compare(x[0], x[2], false);
            p.at(0x1aed4au);
            if (flags.cf || flags.zf) {
                p.at(0x1aed51u); flags.scalar_compare(x[1], x[0], false);
                p.at(0x1aed54u);
                if (flags.cf || flags.zf) {
                    p.at(0x1aed5eu); flags.scalar_compare(x[0], x[2], false);
                    p.store(0x1aed61u, g[esp] + 4u, 4, low_scalar(x[2]));
                    p.at(0x1aed67u); spill_dot = flags.cf || flags.zf;
                } else {
                    p.store(0x1aed56u, g[esp] + 4u, 4, low_scalar(x[1]));
                    p.at(0x1aed5cu); spill_dot = false;
                }
            } else {
                p.at(0x1aed4cu); x[0] = x[2];
                p.at(0x1aed4fu);
            }
        } else {
            p.at(0x1aed3au); x[0] = x[1];
            p.at(0x1aed3du);
        }
        if (spill_dot) p.store(0x1aed69u, g[esp] + 4u, 4, low_scalar(x[0]));
        auto &fp = state.fp;
        fp.push(physics_step_detail::ext(physics_step_detail::f(p.read(0x1aed6fu, g[esp] + 4u, 4))));
        p.call_routed(route, 0x1aed73u, 0x1aed78u, 0x32ccd8u);
        fp.push(physics_step_detail::ext(physics_step_detail::f(p.read(0x1aed78u, g[esi] + 0x24u, 4))));
        p.at(0x1aed7bu); state.compare_and_pop(fp.st(1));
        p.at(0x1aed7du); (void)fp.st(0); fp.pop();
        p.at(0x1aed7fu);
        if (flags.cf) {
            finish(true);
            return;
        }
        p.at(0x1aed85u); x[3] = _mm_setzero_ps();
    }

    x[0] = scalar(0x1aed88u, g[esp] + 0xcu);
    p.at(0x1aed8eu); flags.scalar_compare(x[0], x[3], true);
    test_comparison(0x1aed91u, 0x1aed92u);
    p.at(0x1aed95u);
    if (!flags.pf) {
        finish(true);
        return;
    }

    // The two radius tests use the same instruction sequence at distinct sites.
    const auto outside_radius = [&](std::uint32_t at) {
        x[0] = scalar(at, g[esi] + 0x5cu);
        p.at(at + 5u); flags.scalar_compare(x[0], x[3], true);
        test_comparison(at + 8u, at + 9u);
        p.at(at + 0xcu);
        if (flags.pf) {
            x[0] = scalar(at + 0x15u, g[esi] + 0x5cu);
        } else {
            x[0] = scalar(at + 0xeu, g[edi] + 0x20u);
            p.at(at + 0x13u);
        }
        x[1] = scalar(at + 0x1au, g[esi] + 0x44u);
        p.at(at + 0x1fu); flags.scalar_compare(x[1], x[0], false);
        p.at(at + 0x22u);
        return !flags.cf && !flags.zf;
    };
    p.test8(p.read(0x1aed9bu, g[edi] + 0x14u, 1) & 8u);
    p.at(0x1aed9fu);
    if (!flags.zf) {
        p.test8(p.read(0x1aeda1u, g[esi] + 0x58u, 1) & g[ebx]);
        p.at(0x1aeda4u);
        if (flags.zf || outside_radius(0x1aeda6u)) {
            p.at(0x1aedcau); set_low_byte(g[ebx], flags.logic(0u, 1));
        }
    }
    g[ecx] = p.read(0x1aedccu, g[esi] + 0x58u, 4);
    p.at(0x1aedcfu); p.test8(g[ecx] & 2u);
    p.at(0x1aedd2u);
    if (!flags.zf && outside_radius(0x1aedd4u)) {
        p.at(0x1aedf8u); g[ecx] = flags.logic(g[ecx] & ~2u, 4);
        p.store(0x1aedfbu, g[esi] + 0x58u, 4, g[ecx]);
    }
    p.at(0x1aedfeu); p.test8(g[ebx]);
    p.at(0x1aee00u);
    if (flags.zf) {
        finish(false);
        return;
    }

    // Apply the original weighting calls to the eligible candidate.
    set_low_byte(g[eax], p.read(0x1aee06u, g[esi] + 0x28u, 1));
    g[ecx] = p.read(0x1aee09u, g[esi] + 0x44u, 4);
    x[2] = scalar(0x1aee0cu, g[esi] + 0x48u);
    x[0] = scalar(0x1aee11u, g[edi]);
    p.at(0x1aee15u); p.test8(g[eax]);
    g[eax] = p.read(0x1aee17u, g[edi] + 4u, 4);
    p.push(0x1aee1au, g[eax]);
    p.push(0x1aee1bu, g[ecx]);
    p.at(0x1aee1cu);
    if (!flags.zf) {
        p.call(0x1aee97u, 0x1aee9cu, 0x1ad460u, weight);
        p.at(0x1aee9cu); x[1] = _mm_setzero_ps();
        p.store(0x1aee9fu, g[esi] + 0x4cu, 4, low_scalar(x[1]));
        p.store(0x1aeea4u, g[esi] + 0x50u, 4, low_scalar(x[1]));
        p.store(0x1aeea9u, g[esi] + 0x54u, 4, low_scalar(x[1]));
        x[1] = scalar(0x1aeeaeu, 0x46a0d0u);
        p.at(0x1aeeb6u); flags.scalar_compare(x[1], x[0], false);
        p.at(0x1aeeb9u);
        finish(!flags.cf && !flags.zf);
        return;
    }
    p.call(0x1aee1eu, 0x1aee23u, 0x1ad460u, weight);
    g[eax] = p.read(0x1aee23u, g[esi] + 0x44u, 4);
    x[2] = scalar(0x1aee26u, g[esi] + 0x48u);
    p.store(0x1aee2bu, g[esi] + 0x4cu, 4, low_scalar(x[0]));
    g[edx] = p.read(0x1aee30u, g[edi] + 0x1cu, 4);
    x[0] = scalar(0x1aee33u, g[edi] + 0x18u);
    p.push(0x1aee38u, g[edx]);
    p.push(0x1aee39u, g[eax]);
    p.call(0x1aee3au, 0x1aee3fu, 0x1ad460u, weight);
    g[edx] = p.read(0x1aee3fu, g[esi] + 0x44u, 4);
    x[2] = scalar(0x1aee42u, g[esi] + 0x48u);
    p.store(0x1aee47u, g[esi] + 0x50u, 4, low_scalar(x[0]));
    g[ecx] = p.read(0x1aee4cu, g[edi] + 0xcu, 4);
    x[0] = scalar(0x1aee4fu, g[edi] + 8u);
    p.push(0x1aee54u, g[ecx]);
    p.push(0x1aee55u, g[edx]);
    p.call(0x1aee56u, 0x1aee5bu, 0x1ad460u, weight);
    x[2] = scalar(0x1aee5bu, g[esi] + 0x4cu);
    p.at(0x1aee60u); x[1] = _mm_setzero_ps();
    x[0] = ordered_mul_ss(x[0], scalar(0x1aee63u, g[esp] + 0xcu));
    p.at(0x1aee69u); flags.scalar_compare(x[2], x[1], true);
    test_comparison(0x1aee6cu, 0x1aee6du);
    p.store(0x1aee70u, g[esi] + 0x54u, 4, low_scalar(x[0]));
    p.at(0x1aee75u);
    if (!flags.pf) {
        x[2] = scalar(0x1aee77u, g[esi] + 0x50u);
        p.at(0x1aee7cu); flags.scalar_compare(x[2], x[1], true);
        test_comparison(0x1aee7fu, 0x1aee80u);
        p.at(0x1aee83u);
        if (!flags.pf) {
            p.at(0x1aee85u); flags.scalar_compare(x[0], x[1], true);
            test_comparison(0x1aee88u, 0x1aee89u);
            p.at(0x1aee8cu);
            if (!flags.pf) {
                p.at(0x1aee8eu); set_low_byte(g[ebx], flags.logic(0u, 1));
                p.at(0x1aee90u); set_low_byte(g[eax], g[ebx]);
                g[ebx] = p.pop(0x1aee92u);
                g[ecx] = p.pop(0x1aee93u);
                p.ret(0x1aee94u, 4u);
                return;
            }
        }
    }
    finish(false);
}
} // namespace halo2::native_candidate_fill_score
