#pragma once

#include "gameplay/units/native_tu15_candidate_fill_score.hpp"
#include "physics/runtime/physics_solver_internal.hpp"

namespace halo2::native_candidate_geometry {
using namespace native_object_tick_detail::boundary;
using native_candidate_fill_score::low_scalar;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::scalar_bits;

template<bool LiteralCallbacks, class State, class Route>
void lookup_unit_base(State &state, Route route) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto scalar = [&](auto address) { return scalar_bits(physics_step_detail::r(state.memory, address, 4)); };
    const auto sign_word = [](std::uint32_t value) { return std::uint32_t(std::int16_t(value)); };

    // Resolve the object's definition and read its two base node indices.
    p.push(0xe1c10u, g[ecx]);
    g[ecx] = p.read(0xe1c11u, g[esp] + 8u, 4);
    p.at(0xe1c15u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
    p.push(0xe1c1bu, g[ebx]);
    g[ebx] = p.read(0xe1c1cu, 0x4ecbd0u, 4);
    g[eax] = p.read(0xe1c22u, g[ebx] + 0x44u, 4);
    p.at(0xe1c25u); g[ecx] *= 3u;
    p.at(0xe1c28u); g[ecx] = flags.shift(g[ecx], 2u, 4);
    g[edx] = p.read(0xe1c2bu, g[ecx] + g[eax] + 8u, 4);
    g[eax] = p.read(0xe1c2fu, g[edx], 4);
    g[edx] = p.read(0xe1c31u, 0x4f0414u, 4);
    p.at(0xe1c37u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
    p.at(0xe1c3cu); g[eax] = flags.shift(g[eax], 4u, 4);
    p.push(0xe1c3fu, g[ebp]);
    g[ebp] = p.read(0xe1c40u, g[eax] + g[edx] + 8u, 4);
    g[edx] = (g[edx] & 0xffff0000u) | p.read(0xe1c44u, g[ebp] + 0x254u, 2);
    p.at(0xe1c4bu); flags.minus(g[edx] & 0xffffu, 0xffffffffu, 2);
    p.at(0xe1c4fu);
    bool use_dimensions = flags.zf;
    if (!use_dimensions) {
        g[eax] = (g[eax] & 0xffff0000u) | p.read(0xe1c55u, g[ebp] + 0x256u, 2);
        p.at(0xe1c5cu); flags.minus(g[eax] & 0xffffu, 0xffffu, 2);
        p.at(0xe1c60u);
        use_dimensions = flags.zf;
    }
    if (use_dimensions) {
        // With either node absent, use the object's dimensions and the world up vector.
        p.at(0xe1d56u); g[edx] = g[esp] + 8u;
        p.push(0xe1d5au, g[edx]);
        p.at(0xe1d5bu); g[eax] = g[esp] + 0x14u;
        p.push(0xe1d5fu, g[eax]);
        g[eax] = p.read(0xe1d60u, g[esp] + 0x18u, 4);
        p.at(0xe1d64u); g[ecx] = g[edi];
        p.call_routed(route, 0xe1d66u, 0xe1d6bu, 0xe1b40u);
        x[1] = scalar_bits(p.read(0xe1d6bu, g[edi] + 8u, 4));
        x[0] = scalar_bits(p.read(0xe1d70u, g[esp] + 0x10u, 4));
        p.at(0xe1d76u); x[0] = ordered_mul_ss(x[0], scalar(0x46a0ccu));
        g[eax] = p.read(0xe1d7eu, 0x474d10u, 4);
        g[edx] = p.read(0xe1d83u, g[esp] + 0x14u, 4);
        p.at(0xe1d87u); x[1] = ordered_sum_ss(x[1], x[0]);
        p.store(0xe1d8bu, g[edi] + 8u, 4, low_scalar(x[1]));
        x[1] = scalar_bits(p.read(0xe1d90u, g[eax], 4));
        p.at(0xe1d94u); x[1] = ordered_mul_ss(x[1], x[0]);
        p.store(0xe1d98u, g[esi], 4, low_scalar(x[1]));
        x[1] = scalar_bits(p.read(0xe1d9cu, g[eax] + 4u, 4));
        p.at(0xe1da1u); x[1] = ordered_mul_ss(x[1], x[0]);
        p.store(0xe1da5u, g[esi] + 4u, 4, low_scalar(x[1]));
        x[1] = scalar_bits(p.read(0xe1daau, g[eax] + 8u, 4));
        p.at(0xe1dafu); x[1] = ordered_mul_ss(x[1], x[0]);
        p.store(0xe1db3u, g[esi] + 8u, 4, low_scalar(x[1]));
        g[ecx] = p.read(0xe1db8u, g[ebp] + 0x23cu, 4);
        g[ebp] = p.pop(0xe1dbeu);
        p.store(0xe1dbfu, g[edx], 4, g[ecx]);
        g[ebx] = p.pop(0xe1dc1u);
        g[ecx] = p.pop(0xe1dc2u);
        p.ret(0xe1dc3u, 8u);
        return;
    }

    // Resolve both node matrices using the signed object-relative node array.
    g[ebx] = p.read(0xe1c66u, g[ebx] + 0x44u, 4);
    g[ecx] = p.read(0xe1c69u, g[ecx] + g[ebx] + 8u, 4);
    p.at(0xe1c6du); g[ebx] = sign_word(g[edx]);
    g[edx] = sign_word(p.read(0xe1c70u, g[ecx] + 0x116u, 2));
    p.at(0xe1c77u); g[ebx] = flags.product(g[ebx], 0x34u);
    p.at(0xe1c7au); g[ebx] = flags.plus(g[ebx], g[ecx], 4);
    p.at(0xe1c7cu); g[edx] = flags.plus(g[edx], g[ebx], 4);
    p.at(0xe1c7eu); g[ebx] = sign_word(g[eax]);
    g[eax] = sign_word(p.read(0xe1c81u, g[ecx] + 0x116u, 2));
    p.at(0xe1c88u); g[ebx] = flags.product(g[ebx], 0x34u);
    p.at(0xe1c8bu); g[ebx] = flags.plus(g[ebx], g[ecx], 4);
    g[ecx] = p.read(0xe1c8du, g[ebp] + 0x264u, 4);
    p.at(0xe1c93u); g[ecx] = flags.right(g[ecx], 1u, 4, false);
    p.at(0xe1c95u); g[eax] = flags.plus(g[eax], g[ebx], 4);
    p.at(0xe1c97u); p.test8(g[ecx] & 1u);
    p.at(0xe1c9au);
    if (flags.zf) {
        // Use the first node as the origin and the span between both nodes as the axis.
        p.at(0xe1d04u); g[ecx] = g[edx] + 0x28u;
        p.at(0xe1d07u); g[edx] = g[ecx];
        g[ebx] = p.read(0xe1d09u, g[edx], 4);
        p.store(0xe1d0bu, g[edi], 4, g[ebx]);
        g[ebx] = p.read(0xe1d0du, g[edx] + 4u, 4);
        p.store(0xe1d10u, g[edi] + 4u, 4, g[ebx]);
        g[edx] = p.read(0xe1d13u, g[edx] + 8u, 4);
        p.store(0xe1d16u, g[edi] + 8u, 4, g[edx]);
        x[0] = scalar_bits(p.read(0xe1d19u, g[eax] + 0x28u, 4));
        p.at(0xe1d1eu); x[0] = ordered_difference_ss(x[0], scalar(g[ecx]));
        p.store(0xe1d22u, g[esi], 4, low_scalar(x[0]));
        x[0] = scalar_bits(p.read(0xe1d26u, g[eax] + 0x2cu, 4));
        p.at(0xe1d2bu); x[0] = ordered_difference_ss(x[0], scalar(g[ecx] + 4u));
        p.store(0xe1d30u, g[esi] + 4u, 4, low_scalar(x[0]));
        x[0] = scalar_bits(p.read(0xe1d35u, g[eax] + 0x30u, 4));
        p.at(0xe1d3au); x[0] = ordered_difference_ss(x[0], scalar(g[ecx] + 8u));
        g[ecx] = p.read(0xe1d3fu, g[esp] + 0x14u, 4);
        p.store(0xe1d43u, g[esi] + 8u, 4, low_scalar(x[0]));
        g[eax] = p.read(0xe1d48u, g[ebp] + 0x23cu, 4);
        g[ebp] = p.pop(0xe1d4eu);
        p.store(0xe1d4fu, g[ecx], 4, g[eax]);
        g[ebx] = p.pop(0xe1d51u);
        g[ecx] = p.pop(0xe1d52u);
        p.ret(0xe1d53u, 8u);
        return;
    }

    // The definition can request the midpoint and a fixed axis instead.
    x[1] = scalar_bits(p.read(0xe1c9cu, g[edx] + 0x28u, 4));
    p.at(0xe1ca1u); x[1] = ordered_sum_ss(x[1], scalar(g[eax] + 0x28u));
    x[0] = scalar_bits(p.read(0xe1ca6u, 0x46a0ccu, 4));
    p.at(0xe1caeu); x[1] = ordered_mul_ss(x[1], x[0]);
    p.store(0xe1cb2u, g[edi], 4, low_scalar(x[1]));
    x[1] = scalar_bits(p.read(0xe1cb6u, g[edx] + 0x2cu, 4));
    p.at(0xe1cbbu); x[1] = ordered_sum_ss(x[1], scalar(g[eax] + 0x2cu));
    p.at(0xe1cc0u); x[1] = ordered_mul_ss(x[1], x[0]);
    p.store(0xe1cc4u, g[edi] + 4u, 4, low_scalar(x[1]));
    x[1] = scalar_bits(p.read(0xe1cc9u, g[edx] + 0x30u, 4));
    p.at(0xe1cceu); x[1] = ordered_sum_ss(x[1], scalar(g[eax] + 0x30u));
    g[edx] = p.read(0xe1cd3u, 0x474d04u, 4);
    p.at(0xe1cd9u); x[1] = ordered_mul_ss(x[1], x[0]);
    p.store(0xe1cddu, g[edi] + 8u, 4, low_scalar(x[1]));
    g[eax] = p.read(0xe1ce2u, g[edx], 4);
    p.store(0xe1ce4u, g[esi], 4, g[eax]);
    g[ecx] = p.read(0xe1ce6u, g[edx] + 4u, 4);
    p.store(0xe1ce9u, g[esi] + 4u, 4, g[ecx]);
    g[edx] = p.read(0xe1cecu, g[edx] + 8u, 4);
    g[ecx] = p.read(0xe1cefu, g[esp] + 0x14u, 4);
    p.store(0xe1cf3u, g[esi] + 8u, 4, g[edx]);
    g[eax] = p.read(0xe1cf6u, g[ebp] + 0x23cu, 4);
    g[ebp] = p.pop(0xe1cfcu);
    p.store(0xe1cfdu, g[ecx], 4, g[eax]);
    g[ebx] = p.pop(0xe1cffu);
    g[ecx] = p.pop(0xe1d00u);
    p.ret(0xe1d01u, 8u);
}

// Both marker projections clamp with the same x87 instruction sequence.
// Round each scaled coordinate to single precision before returning to SSE.
template<std::uint32_t Start, unsigned Y, unsigned Z, class State, class Boundary, class Spill>
void clamp_to_radius(State &state, Boundary &p, Spill spill) {
    using physics_solver_detail::divide;
    using physics_solver_detail::root;
    using physics_step_detail::ext;
    using physics_step_detail::f;
    using physics_step_detail::mul;
    auto &fp = state.fp;
    const auto load = [&](auto pc, unsigned offset) {
        return ext(f(p.read(pc, p.gp[esp] + offset, 4)));
    };
    const auto scale_coordinate = [&](std::uint32_t pc, unsigned offset, unsigned reg) {
        fp.push(load(pc, offset));
        p.at(pc + (offset == 0 ? 3u : 4u));
        fp.st(0) = mul(fp.st(0), fp.st(1));
        const auto store = pc + (offset == 0 ? 5u : 6u);
        p.at(store);
        const auto address = p.gp[esp] + offset;
        const auto bits = spill(fp.st(0), fp.status);
        physics_step_detail::w(state.memory, state.observe, store, address, 4, bits);
        fp.pop();
        state.xmm[reg] = scalar_bits(p.read(store + (offset == 0 ? 3u : 4u), address, 4));
    };

    fp.push(load(Start, 0x10u));
    p.at(Start + 4u);
    fp.st(0) = root(fp.st(0));
    const auto radius = load(Start + 6u, 0x14u);
    fp.st(0) = divide(radius, fp.st(0));
    scale_coordinate(Start + 0xau, 0u, 2u);
    scale_coordinate(Start + 0x17u, 4u, Y);
    scale_coordinate(Start + 0x27u, 8u, Z);
    p.at(Start + 0x37u);
    (void)fp.st(0);
    fp.pop();
}

template<bool LiteralCallbacks, class State, class BaseGeometry, class ProjectMarker>
void unit(State &state, BaseGeometry base_geometry, ProjectMarker project_marker) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto read = [&](auto address) { return physics_step_detail::r(state.memory, address, 4); };
    const auto scalar = [&](auto address) { return scalar_bits(read(address)); };

    p.at(0x1aeed0u); g[esp] = flags.minus(g[esp], 0x1cu, 4);
    p.push(0x1aeed3u, g[ebx]);
    p.push(0x1aeed4u, g[esi]);
    p.push(0x1aeed5u, g[edi]);
    p.at(0x1aeed6u); g[eax] = g[esp] + 0xcu;
    p.push(0x1aeedau, g[eax]);
    p.push(0x1aeedbu, g[ecx]);
    p.at(0x1aeedcu); g[esi] = g[esp] + 0x24u;
    p.at(0x1aeee0u); g[edi] = g[esp] + 0x18u;
    p.at(0x1aeee4u); set_low_byte(g[ebx], flags.logic(0u, 1));
    p.call(0x1aeee6u, 0x1aeeebu, 0xe1c10u, base_geometry);
    p.at(0x1aeeebu); x[0] = scalar(g[esp] + 0xcu);
    p.at(0x1aeef1u); flags.scalar_compare(x[0], scalar(0x46a0ecu), false);
    p.at(0x1aeef8u);
    if (flags.cf || flags.zf) {
        g[edi] = p.pop(0x1aef20u);
        g[esi] = p.pop(0x1aef21u);
        p.at(0x1aef22u); set_low_byte(g[eax], g[ebx] & 0xffu);
        g[ebx] = p.pop(0x1aef24u);
        p.at(0x1aef25u); g[esp] = flags.plus(g[esp], 0x1cu, 4);
        p.ret(0x1aef28u, 12u);
        return;
    }

    // The base geometry supplies the origin and axes for the marker projection.
    p.at(0x1aeefau); g[edx] = read(g[esp] + 0xcu);
    p.push(0x1aeefeu, g[edx]);
    p.at(0x1aeeffu); g[edx] = read(g[esp] + 0x38u);
    p.at(0x1aef03u); g[eax] = g[edi];
    p.at(0x1aef05u); g[edi] = read(g[esp] + 0x30u);
    p.push(0x1aef09u, g[eax]);
    p.at(0x1aef0au); g[eax] = read(g[esp] + 0x38u);
    p.at(0x1aef0eu); g[ecx] = g[esi];
    p.call(0x1aef10u, 0x1aef15u, 0x1aef30u, project_marker);
    g[edi] = p.pop(0x1aef15u);
    g[esi] = p.pop(0x1aef16u);
    p.at(0x1aef17u); set_low_byte(g[eax], 0x1u);
    g[ebx] = p.pop(0x1aef19u);
    p.at(0x1aef1au); g[esp] = flags.plus(g[esp], 0x1cu, 4);
    p.ret(0x1aef1du, 12u);
}

template<bool LiteralCallbacks, class State, class Spill>
void marker(State &state, Spill spill) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto read = [&](auto address) { return physics_step_detail::r(state.memory, address, 4); };
    const auto scalar = [&](auto address) { return scalar_bits(read(address)); };

    // The cross product gives the plane normal used to solve the segment projection.
    p.at(0x1aef30u); g[esp] = flags.minus(g[esp], 0xcu, 4);
    p.at(0x1aef33u); x[5] = scalar(g[eax] + 0x8u);
    p.at(0x1aef38u); x[0] = scalar(g[ecx] + 0x8u);
    p.at(0x1aef3du); x[0] = ordered_mul_ss(x[0], scalar(g[eax] + 0x4u));
    p.at(0x1aef42u); x[5] = ordered_mul_ss(x[5], scalar(g[ecx] + 0x4u));
    p.at(0x1aef47u); x[6] = scalar(g[ecx] + 0x8u);
    p.at(0x1aef4cu); x[6] = ordered_mul_ss(x[6], scalar(g[eax]));
    p.at(0x1aef50u); x[7] = scalar(g[ecx]);
    p.at(0x1aef54u); x[7] = ordered_mul_ss(x[7], scalar(g[eax] + 0x4u));
    p.at(0x1aef59u); x[4] = _mm_setzero_ps();
    p.at(0x1aef5cu); x[5] = ordered_difference_ss(x[5], x[0]);
    p.at(0x1aef60u); x[0] = scalar(g[ecx]);
    p.at(0x1aef64u); x[0] = ordered_mul_ss(x[0], scalar(g[eax] + 0x8u));
    p.at(0x1aef69u); x[6] = ordered_difference_ss(x[6], x[0]);
    p.at(0x1aef6du); x[0] = scalar(g[eax]);
    p.at(0x1aef71u); x[0] = ordered_mul_ss(x[0], scalar(g[ecx] + 0x4u));
    p.at(0x1aef76u); x[7] = ordered_difference_ss(x[7], x[0]);
    p.at(0x1aef7au); x[0] = x[6];
    p.at(0x1aef7du); x[0] = ordered_mul_ss(x[0], x[6]);
    p.at(0x1aef81u); x[1] = x[7];
    p.at(0x1aef84u); x[1] = ordered_mul_ss(x[1], x[7]);
    p.at(0x1aef88u); x[0] = ordered_sum_ss(x[0], x[1]);
    p.at(0x1aef8cu); x[1] = x[5];
    p.at(0x1aef8fu); x[1] = ordered_mul_ss(x[1], x[5]);
    p.at(0x1aef93u); x[0] = ordered_sum_ss(x[0], x[1]);
    p.at(0x1aef97u); flags.scalar_compare(x[0], x[4], false);
    p.push(0x1aef9au, g[esi]);
    p.at(0x1aef9bu); g[esi] = read(g[esp] + 0x14u);
    p.store(0x1aef9fu, g[esp] + 0x14u, 4, low_scalar(x[0]));
    p.at(0x1aefa5u);
    if (flags.cf || flags.zf) {
        // A degenerate normal leaves the projection at the supplied origin.
        p.push(0x1af06eu, g[ebx]);
        p.at(0x1af06fu); g[ebx] = read(g[esi]);
        p.at(0x1af071u); g[ecx] = g[edx];
        p.store(0x1af073u, g[ecx], 4, g[ebx]);
        p.at(0x1af075u); g[ebx] = read(g[esi] + 0x4u);
        p.store(0x1af078u, g[ecx] + 0x4u, 4, g[ebx]);
        p.at(0x1af07bu); g[esi] = read(g[esi] + 0x8u);
        p.store(0x1af07eu, g[ecx] + 0x8u, 4, g[esi]);
        g[ebx] = p.pop(0x1af081u);
    } else {
        p.at(0x1aefabu); x[4] = scalar(g[edi] + 0x8u);
        p.at(0x1aefb0u); x[4] = ordered_difference_ss(x[4], scalar(g[esi] + 0x8u));
        p.at(0x1aefb5u); x[3] = scalar(g[edi] + 0x4u);
        p.at(0x1aefbau); x[3] = ordered_difference_ss(x[3], scalar(g[esi] + 0x4u));
        p.at(0x1aefbfu); x[2] = scalar(g[eax] + 0x8u);
        p.at(0x1aefc4u); x[1] = scalar(g[edi]);
        p.at(0x1aefc8u); x[1] = ordered_difference_ss(x[1], scalar(g[esi]));
        p.at(0x1aefccu); x[0] = x[4];
        p.at(0x1aefcfu); x[0] = ordered_mul_ss(x[0], scalar(g[eax] + 0x4u));
        p.at(0x1aefd4u); x[2] = ordered_mul_ss(x[2], x[3]);
        p.at(0x1aefd8u); x[2] = ordered_difference_ss(x[2], x[0]);
        p.at(0x1aefdcu); x[0] = scalar(g[eax]);
        p.at(0x1aefe0u); x[0] = ordered_mul_ss(x[0], x[4]);
        p.at(0x1aefe4u); x[4] = scalar(g[eax] + 0x8u);
        p.at(0x1aefe9u); x[4] = ordered_mul_ss(x[4], x[1]);
        p.at(0x1aefedu); x[1] = ordered_mul_ss(x[1], scalar(g[eax] + 0x4u));
        p.at(0x1aeff2u); x[0] = ordered_difference_ss(x[0], x[4]);
        p.at(0x1aeff6u); x[4] = scalar(g[eax]);
        p.at(0x1aeffau); x[4] = ordered_mul_ss(x[4], x[3]);
        p.at(0x1aeffeu); x[1] = ordered_difference_ss(x[1], x[4]);
        p.at(0x1af002u); x[0] = ordered_mul_ss(x[0], x[6]);
        p.at(0x1af006u); x[1] = ordered_mul_ss(x[1], x[7]);
        p.at(0x1af00au); x[0] = ordered_sum_ss(x[0], x[1]);
        p.at(0x1af00eu); x[1] = _mm_setzero_ps();
        p.at(0x1af011u); x[2] = ordered_mul_ss(x[2], x[5]);
        p.at(0x1af015u); x[0] = ordered_sum_ss(x[0], x[2]);
        p.at(0x1af019u); x[0] = _mm_div_ss(x[0], scalar(g[esp] + 0x14u));
        p.at(0x1af01fu); flags.scalar_compare(x[1], x[0], false);
        // Clip the segment parameter before it is applied to the second axis.
        p.at(0x1af022u);
        bool clamp_parameter = !flags.cf && !flags.zf;
        if (!clamp_parameter) {
            p.at(0x1af024u); x[1] = scalar(0x46a0d0u);
            p.at(0x1af02cu); flags.scalar_compare(x[0], x[1], false);
            p.at(0x1af02fu);
            clamp_parameter = !flags.cf && !flags.zf;
        }
        if (clamp_parameter) {
            p.at(0x1af031u); x[0] = x[1];
        }
        p.at(0x1af034u); x[1] = scalar(g[ecx]);
        p.at(0x1af038u); x[4] = _mm_setzero_ps();
        p.at(0x1af03bu); x[1] = ordered_mul_ss(x[1], x[0]);
        p.at(0x1af03fu); x[1] = ordered_sum_ss(x[1], scalar(g[esi]));
        p.store(0x1af043u, g[edx], 4, low_scalar(x[1]));
        p.at(0x1af047u); x[1] = x[0];
        p.at(0x1af04au); x[1] = ordered_mul_ss(x[1], scalar(g[ecx] + 0x4u));
        p.at(0x1af04fu); x[1] = ordered_sum_ss(x[1], scalar(g[esi] + 0x4u));
        p.store(0x1af054u, g[edx] + 0x4u, 4, low_scalar(x[1]));
        p.at(0x1af059u); x[1] = scalar(g[ecx] + 0x8u);
        p.at(0x1af05eu); x[1] = ordered_mul_ss(x[1], x[0]);
        p.at(0x1af062u); x[1] = ordered_sum_ss(x[1], scalar(g[esi] + 0x8u));
        p.store(0x1af067u, g[edx] + 0x8u, 4, low_scalar(x[1]));
        p.at(0x1af06cu);
    }

    // Remove the axial component, then bound the remaining displacement.
    p.at(0x1af082u); x[0] = scalar(g[edx]);
    p.at(0x1af086u); x[0] = ordered_difference_ss(x[0], scalar(g[edi]));
    p.at(0x1af08au); x[3] = scalar(g[edx] + 0x8u);
    p.at(0x1af08fu); x[3] = ordered_difference_ss(x[3], scalar(g[edi] + 0x8u));
    p.at(0x1af094u); x[2] = scalar(g[eax] + 0x8u);
    p.at(0x1af099u); x[5] = scalar(g[eax]);
    p.at(0x1af09du); x[1] = scalar(g[edx] + 0x4u);
    p.at(0x1af0a2u); x[1] = ordered_difference_ss(x[1], scalar(g[edi] + 0x4u));
    p.at(0x1af0a7u); x[2] = ordered_mul_ss(x[2], x[3]);
    p.at(0x1af0abu); x[5] = ordered_mul_ss(x[5], x[0]);
    p.at(0x1af0afu); x[2] = ordered_sum_ss(x[2], x[5]);
    p.at(0x1af0b3u); x[5] = x[1];
    p.at(0x1af0b6u); x[5] = ordered_mul_ss(x[5], scalar(g[eax] + 0x4u));
    p.at(0x1af0bbu); x[2] = ordered_sum_ss(x[2], x[5]);
    p.at(0x1af0bfu); x[4] = ordered_difference_ss(x[4], x[2]);
    p.at(0x1af0c3u); x[2] = scalar(g[eax]);
    p.at(0x1af0c7u); x[2] = ordered_mul_ss(x[2], x[4]);
    p.at(0x1af0cbu); x[2] = ordered_sum_ss(x[2], x[0]);
    p.at(0x1af0cfu); x[0] = x[4];
    p.at(0x1af0d2u); x[0] = ordered_mul_ss(x[0], scalar(g[eax] + 0x4u));
    p.at(0x1af0d7u); x[0] = ordered_sum_ss(x[0], x[1]);
    p.at(0x1af0dbu); x[1] = scalar(g[eax] + 0x8u);
    p.at(0x1af0e0u); x[1] = ordered_mul_ss(x[1], x[4]);
    p.at(0x1af0e4u); x[1] = ordered_sum_ss(x[1], x[3]);
    p.at(0x1af0e8u); x[3] = x[1];
    p.at(0x1af0ebu); x[3] = ordered_mul_ss(x[3], x[1]);
    p.at(0x1af0efu); x[4] = x[0];
    p.at(0x1af0f2u); x[4] = ordered_mul_ss(x[4], x[0]);
    p.at(0x1af0f6u); x[3] = ordered_sum_ss(x[3], x[4]);
    p.at(0x1af0fau); x[4] = x[2];
    p.at(0x1af0fdu); x[4] = ordered_mul_ss(x[4], x[2]);
    p.at(0x1af101u); x[3] = ordered_sum_ss(x[3], x[4]);
    p.at(0x1af105u); x[4] = scalar(g[esp] + 0x18u);
    p.at(0x1af10bu); x[5] = x[4];
    p.at(0x1af10eu); x[5] = ordered_mul_ss(x[5], x[4]);
    p.at(0x1af112u); flags.scalar_compare(x[3], x[5], false);
    p.store(0x1af115u, g[esp] + 0x4u, 4, low_scalar(x[2]));
    p.store(0x1af11bu, g[esp] + 0x8u, 4, low_scalar(x[0]));
    p.store(0x1af121u, g[esp] + 0xcu, 4, low_scalar(x[1]));
    p.store(0x1af127u, g[esp] + 0x14u, 4, low_scalar(x[3]));
    g[esi] = p.pop(0x1af12du);
    p.at(0x1af12eu);
    if (!flags.cf && !flags.zf)
        clamp_to_radius<0x1af130u, 0u, 1u>(state, p, spill);

    p.at(0x1af169u); x[3] = scalar(g[edx]);
    p.at(0x1af16du); x[3] = ordered_difference_ss(x[3], x[2]);
    p.at(0x1af171u); x[2] = scalar(g[edx] + 0x4u);
    p.at(0x1af176u); x[2] = ordered_difference_ss(x[2], x[0]);
    p.at(0x1af17au); x[0] = scalar(g[edx] + 0x8u);
    p.at(0x1af17fu); x[0] = ordered_difference_ss(x[0], x[1]);
    p.store(0x1af183u, g[edx], 4, low_scalar(x[3]));
    p.store(0x1af187u, g[edx] + 0x4u, 4, low_scalar(x[2]));
    p.store(0x1af18cu, g[edx] + 0x8u, 4, low_scalar(x[0]));
    p.at(0x1af191u); g[esp] = flags.plus(g[esp], 0xcu, 4);
    p.ret(0x1af194u, 8u);
}

template<bool LiteralCallbacks, class State, class Spill>
void default_marker(State &state, Spill spill) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto read = [&](auto address) { return physics_step_detail::r(state.memory, address, 4); };
    const auto scalar = [&](auto address) { return scalar_bits(read(address)); };

    p.at(0x1af1a0u); g[esp] = flags.minus(g[esp], 0xcu, 4);
    p.at(0x1af1a3u); x[3] = _mm_setzero_ps();
    p.push(0x1af1a6u, g[ebx]);
    p.push(0x1af1a7u, g[esi]);
    p.at(0x1af1a8u); g[esi] = read(g[esp] + 0x18u);
    p.at(0x1af1acu); g[ebx] = read(g[esi]);
    p.push(0x1af1aeu, g[edi]);
    p.at(0x1af1afu); g[edi] = g[ecx];
    p.store(0x1af1b1u, g[edi], 4, g[ebx]);
    p.at(0x1af1b3u); g[ebx] = read(g[esi] + 0x4u);
    p.store(0x1af1b6u, g[edi] + 0x4u, 4, g[ebx]);
    p.at(0x1af1b9u); g[esi] = read(g[esi] + 0x8u);
    p.store(0x1af1bcu, g[edi] + 0x8u, 4, g[esi]);

    // Project the origin-to-point displacement into the plane normal to the axis.
    p.at(0x1af1bfu); x[0] = scalar(g[ecx]);
    p.at(0x1af1c3u); x[0] = ordered_difference_ss(x[0], scalar(g[edx]));
    p.at(0x1af1c7u); x[4] = scalar(g[ecx] + 0x4u);
    p.at(0x1af1ccu); x[4] = ordered_difference_ss(x[4], scalar(g[edx] + 0x4u));
    p.at(0x1af1d1u); x[1] = scalar(g[eax] + 0x4u);
    p.at(0x1af1d6u); x[2] = scalar(g[eax]);
    p.at(0x1af1dau); x[5] = scalar(g[ecx] + 0x8u);
    p.at(0x1af1dfu); x[5] = ordered_difference_ss(x[5], scalar(g[edx] + 0x8u));
    p.at(0x1af1e4u); x[1] = ordered_mul_ss(x[1], x[4]);
    p.at(0x1af1e8u); x[2] = ordered_mul_ss(x[2], x[0]);
    p.at(0x1af1ecu); x[1] = ordered_sum_ss(x[1], x[2]);
    p.at(0x1af1f0u); x[2] = scalar(g[eax] + 0x8u);
    p.at(0x1af1f5u); x[2] = ordered_mul_ss(x[2], x[5]);
    p.at(0x1af1f9u); x[1] = ordered_sum_ss(x[1], x[2]);
    p.at(0x1af1fdu); x[2] = scalar(g[eax]);
    p.at(0x1af201u); x[3] = ordered_difference_ss(x[3], x[1]);
    p.at(0x1af205u); x[1] = scalar(g[eax] + 0x4u);
    p.at(0x1af20au); x[2] = ordered_mul_ss(x[2], x[3]);
    p.at(0x1af20eu); x[2] = ordered_sum_ss(x[2], x[0]);
    p.at(0x1af212u); x[0] = scalar(g[eax] + 0x8u);
    p.at(0x1af217u); x[1] = ordered_mul_ss(x[1], x[3]);
    p.at(0x1af21bu); x[1] = ordered_sum_ss(x[1], x[4]);
    p.at(0x1af21fu); x[0] = ordered_mul_ss(x[0], x[3]);
    p.at(0x1af223u); x[0] = ordered_sum_ss(x[0], x[5]);
    p.at(0x1af227u); x[3] = x[0];
    p.at(0x1af22au); x[3] = ordered_mul_ss(x[3], x[0]);
    p.at(0x1af22eu); x[4] = x[1];
    p.at(0x1af231u); x[4] = ordered_mul_ss(x[4], x[1]);
    p.at(0x1af235u); x[3] = ordered_sum_ss(x[3], x[4]);
    p.at(0x1af239u); x[4] = x[2];
    p.at(0x1af23cu); x[4] = ordered_mul_ss(x[4], x[2]);
    p.at(0x1af240u); x[3] = ordered_sum_ss(x[3], x[4]);
    p.at(0x1af244u); x[4] = scalar(g[esp] + 0x20u);
    g[edi] = p.pop(0x1af24au);
    p.at(0x1af24bu); x[5] = x[4];
    p.at(0x1af24eu); x[5] = ordered_mul_ss(x[5], x[4]);
    p.at(0x1af252u); flags.scalar_compare(x[3], x[5], false);
    g[esi] = p.pop(0x1af255u);
    p.store(0x1af256u, g[esp] + 0x4u, 4, low_scalar(x[2]));
    p.store(0x1af25cu, g[esp] + 0x8u, 4, low_scalar(x[1]));
    p.store(0x1af262u, g[esp] + 0xcu, 4, low_scalar(x[0]));
    p.store(0x1af268u, g[esp] + 0x14u, 4, low_scalar(x[3]));
    g[ebx] = p.pop(0x1af26eu);
    p.at(0x1af26fu);
    if (!flags.cf && !flags.zf)
        clamp_to_radius<0x1af271u, 1u, 0u>(state, p, spill);

    p.at(0x1af2aau); x[3] = scalar(g[ecx]);
    p.at(0x1af2aeu); x[3] = ordered_difference_ss(x[3], x[2]);
    p.at(0x1af2b2u); x[2] = scalar(g[ecx] + 0x4u);
    p.at(0x1af2b7u); x[2] = ordered_difference_ss(x[2], x[1]);
    p.at(0x1af2bbu); x[1] = scalar(g[ecx] + 0x8u);
    p.at(0x1af2c0u); x[1] = ordered_difference_ss(x[1], x[0]);
    p.store(0x1af2c4u, g[ecx], 4, low_scalar(x[3]));
    p.store(0x1af2c8u, g[ecx] + 0x4u, 4, low_scalar(x[2]));
    p.store(0x1af2cdu, g[ecx] + 0x8u, 4, low_scalar(x[1]));
    p.at(0x1af2d2u); g[esp] = flags.plus(g[esp], 0xcu, 4);
    p.ret(0x1af2d5u, 8u);
}

template<bool LiteralCallbacks, class State>
void weight(State &state) {
    Port<State, true, LiteralCallbacks> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = state.xmm;
    const auto read = [&](auto address) { return physics_step_detail::r(state.memory, address, 4); };
    const auto scalar = [&](auto address) { return scalar_bits(read(address)); };

    p.at(0x1ad460u); flags.scalar_compare(x[2], x[0], false);
    p.at(0x1ad463u); x[4] = scalar(0x46a0ccu);
    p.at(0x1ad46bu); x[6] = scalar(0x46a0d0u);
    p.at(0x1ad473u); x[5] = _mm_setzero_ps();
    p.at(0x1ad476u); x[1] = x[0];
    p.at(0x1ad479u); x[1] = ordered_mul_ss(x[1], x[4]);
    // The angular weight is flat at either endpoint of the authored falloff.
    p.at(0x1ad47du);
    if (!flags.cf) {
        p.at(0x1ad47fu); x[3] = x[5];
        p.at(0x1ad482u);
    } else {
        p.at(0x1ad484u); flags.scalar_compare(x[1], x[2], false);
        p.at(0x1ad487u);
        if (!flags.cf) {
            p.at(0x1ad489u); x[3] = x[6];
            p.at(0x1ad48cu);
        } else {
            p.at(0x1ad48eu); x[3] = x[0];
            p.at(0x1ad491u); x[3] = ordered_difference_ss(x[3], x[2]);
            p.at(0x1ad495u); x[0] = ordered_difference_ss(x[0], x[1]);
            p.at(0x1ad499u); x[3] = _mm_div_ss(x[3], x[0]);
        }
    }

    // The distance weight uses the same piecewise falloff and multiplies the angular weight.
    p.at(0x1ad49du); x[1] = scalar(g[esp] + 0x8u);
    p.at(0x1ad4a3u); x[2] = x[1];
    p.at(0x1ad4a6u); x[2] = ordered_mul_ss(x[2], x[4]);
    p.at(0x1ad4aau); x[4] = scalar(g[esp] + 0x4u);
    p.at(0x1ad4b0u); flags.scalar_compare(x[4], x[1], false);
    p.at(0x1ad4b3u);
    if (!flags.cf) {
        p.at(0x1ad4b5u); x[0] = x[5];
        p.at(0x1ad4b8u); x[0] = ordered_mul_ss(x[0], x[3]);
        p.ret(0x1ad4bcu, 8u);
        return;
    }
    p.at(0x1ad4bfu); flags.scalar_compare(x[2], x[4], false);
    p.at(0x1ad4c2u);
    if (!flags.cf) {
        p.at(0x1ad4c4u); x[0] = x[6];
        p.at(0x1ad4c7u); x[0] = ordered_mul_ss(x[0], x[3]);
        p.ret(0x1ad4cbu, 8u);
        return;
    }
    p.at(0x1ad4ceu); x[0] = x[1];
    p.at(0x1ad4d1u); x[0] = ordered_difference_ss(x[0], x[4]);
    p.at(0x1ad4d5u); x[1] = ordered_difference_ss(x[1], x[2]);
    p.at(0x1ad4d9u); x[0] = _mm_div_ss(x[0], x[1]);
    p.at(0x1ad4ddu); x[0] = ordered_mul_ss(x[0], x[3]);
    p.ret(0x1ad4e1u, 8u);
}

} // namespace halo2::native_candidate_geometry
