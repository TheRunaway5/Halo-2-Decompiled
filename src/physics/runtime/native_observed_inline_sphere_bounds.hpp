#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_codec_rotation_interpolation_arithmetic.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_observed_inline_sphere_bounds {

template<bool Literal, class State>
void box(State &s) {
    using namespace native_object_tick_detail::boundary;
    using native_codec_rotation_interpolation_detail::ordered_add;
    using native_codec_rotation_interpolation_detail::ordered_multiply;
    Port<State, true, Literal> p{s, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &x = s.xmm;
    const auto store = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        p.at(pc);
        physics_step_detail::vw(s.memory, s.observe, pc, address, value);
    };
    const auto add = [&](auto lhs, auto rhs) { return ordered_add(s.image, lhs, rhs); };
    const auto multiply = [&](auto lhs, auto rhs) { return ordered_multiply(s.image, lhs, rhs); };

    p.at(0x306690u);
    native_crt_stack::push(s, 0x306690u, g[ebp]);
    p.at(0x306691u); g[ebp] = g[esp];
    p.at(0x306693u); g[esp] = flags.logic(g[esp] & ~15u, 4u);
    p.at(0x306696u); g[esp] = flags.minus(g[esp], 16u, 4u);
    g[ecx] = p.read(0x306699u, g[ebp] + 0xcu, 4u);
    x[0] = p.read_vector(0x30669cu, g[ecx]);
    g[ecx] = p.read(0x30669fu, g[ebp] + 8u, 4u);
    x[2] = p.read_vector(0x3066a2u, g[ecx] + 0x20u);
    x[3] = p.read_vector(0x3066a6u, 0x461950u);
    g[edx] = p.read(0x3066adu, g[ebp] + 0x10u, 4u);
    g[eax] = p.read(0x3066b0u, g[ebp] + 0x14u, 4u);

    p.at(0x3066b3u); x[4] = x[0];
    p.at(0x3066b6u); x[4] = _mm_shuffle_ps(x[4], x[0], 0xaau);
    p.at(0x3066bau); x[4] = multiply(x[4], x[2]);
    p.at(0x3066bdu); x[2] = x[4];
    p.at(0x3066c0u); x[4] = x[0];
    p.at(0x3066c3u); x[4] = _mm_shuffle_ps(x[4], x[0], 0x55u);
    p.store(0x3066c7u, g[esp] + 0xcu, 4u, g[edx]);
    const auto margin = p.read(0x3066cbu, g[esp] + 0xcu, 4u);
    x[1] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(margin)));
    p.at(0x3066d1u); x[1] = _mm_shuffle_ps(x[1], x[1], 0u);
    p.at(0x3066d5u); x[5] = x[0];
    p.at(0x3066d8u); x[5] = _mm_shuffle_ps(x[5], x[0], 0u);
    p.at(0x3066dcu); x[2] = _mm_and_ps(x[2], x[3]);
    p.at(0x3066dfu); x[2] = add(x[2], x[1]);
    x[1] = p.read_vector(0x3066e2u, g[ecx] + 0x10u);
    p.at(0x3066e6u); x[4] = multiply(x[4], x[1]);
    x[1] = p.read_vector(0x3066e9u, g[ecx]);
    p.at(0x3066ecu); x[5] = multiply(x[5], x[1]);
    p.at(0x3066efu); x[5] = _mm_and_ps(x[5], x[3]);
    p.at(0x3066f2u); x[4] = _mm_and_ps(x[4], x[3]);
    p.at(0x3066f5u); x[0] = x[5];
    p.at(0x3066f8u); x[0] = add(x[0], x[4]);
    p.at(0x3066fbu); x[0] = add(x[0], x[2]);

    const auto output = g[eax];
    store(0x3066feu, output + 0x10u, x[0]);
    x[1] = p.read_vector(0x306702u, 0x461960u);
    p.at(0x306709u); x[0] = _mm_xor_ps(x[0], x[1]);
    store(0x30670cu, output, x[0]);
    // The first bound can overlap the transform or the second bound.
    x[0] = p.read_vector(0x30670fu, g[ecx] + 0x30u);
    x[1] = p.read_vector(0x306713u, output + 0x10u);
    p.at(0x306717u); x[1] = add(x[1], x[0]);
    store(0x30671au, output + 0x10u, x[1]);
    x[0] = p.read_vector(0x30671eu, g[ecx] + 0x30u);
    x[1] = p.read_vector(0x306722u, output);
    p.at(0x306725u); x[1] = add(x[1], x[0]);
    store(0x306728u, output, x[1]);
    p.at(0x30672bu); g[esp] = g[ebp];
    g[ebp] = p.pop(0x30672du);
    p.ret(0x30672eu, 0);
}

template<bool Literal, class State, class Box, class Arguments = std::nullptr_t>
void convex_box(State &s, Box project, Arguments args = nullptr) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> p{s, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &stack = g[esp];
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(s, pc, value);
    };

    constexpr bool forwarded = !std::is_same_v<Arguments, std::nullptr_t>;
    if constexpr (forwarded) { p.at(0x306760u); g[eax] = args.output; }
    else g[eax] = p.read(0x306760u, stack + 0xcu, 4u);
    {
        native_raw_x87_detail::Scope fp{s};
        const auto read = [&](std::uint32_t pc, std::uint32_t address) {
            std::uint32_t value{};
            fp.io([&] { value = p.read(pc, address, 4u); });
            return value;
        };
        std::uint32_t margin{};
        if constexpr (forwarded) { p.at(0x306764u); margin = args.margin; }
        else margin = read(0x306764u, stack + 8u);
        fp.require_capacity(1);
        asm volatile("flds %0" :: "m"(margin) : "memory", "st");
        const auto radius = read(0x306768u, g[ecx] + 0xcu);
        asm volatile("fadds %0" :: "m"(radius) : "memory", "st");
        if constexpr (forwarded) {
            // Neither save can invoke a callback on the admitted frame.
            // Keep both pushes before FSTP overwrites the second word.
            fp.io([&] {
                push(0x30676bu, g[eax]);
                push(0x30676cu, g[ecx]);
                p.at(0x30676du);
                g[ecx] = flags.plus(g[ecx], 0x10u, 4u);
                p.at(0x306770u);
            });
        } else {
            fp.io([&] { push(0x30676bu, g[eax]); });
            fp.io([&] { push(0x30676cu, g[ecx]); });
            fp.io([&] { p.at(0x30676du); });
            g[ecx] = flags.plus(g[ecx], 0x10u, 4u);
            fp.io([&] { p.at(0x306770u); });
        }
        fp.store_single(0x306770u, stack);
    }
    push(0x306773u, g[ecx]);
    if constexpr (forwarded) { p.at(0x306774u); g[ecx] = args.transform; }
    else g[ecx] = p.read(0x306774u, stack + 0x10u, 4u);
    push(0x306778u, g[ecx]);
    push(0x306779u, 0x30677eu);
    project(s);
    p.at(0x30677eu); stack = flags.plus(stack, 0x10u, 4u);
    p.ret(0x306781u, 12u);
}

// The generated owner exposes the source stack, GP, XMM and the observer's
// ordered pair of 8-byte writes for each MOVAPS. Keep this boundary alongside
// the factory's typed entry, whose transform workspace is private.
template<bool Literal, class State>
void run(State &s) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> p{s, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &f = p.flags;
    auto &x = s.xmm;
    const auto at = [&](std::uint32_t pc) { p.at(pc); };
    const auto push = [&](std::uint32_t pc, Register reg) {
        at(pc);
        native_crt_stack::push(s, pc, g[reg]);
    };
    const auto load_scalar = [&](std::uint32_t pc, unsigned lane) {
        const auto bits = p.read(pc, g[esp]+0xcu, 4u);
        x[lane] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    };
    const auto add = [](auto lhs, auto rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addps %1,%0":"+x"(lhs):"x"(rhs));
        return lhs;
#else
        return _mm_add_ps(lhs,rhs);
#endif
    };
    const auto mul = [](auto lhs, auto rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("mulps %1,%0":"+x"(lhs):"x"(rhs));
        return lhs;
#else
        return _mm_mul_ps(lhs,rhs);
#endif
    };
    const auto vector_store = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        physics_step_detail::vw(s.memory, s.observe, pc, address, value);
    };

    push(0x306de0u, ebp);
    at(0x306de1u); g[ebp] = g[esp];
    at(0x306de3u); g[esp] = f.logic(g[esp] & ~15u, 4u);
    at(0x306de6u); g[esp] = f.minus(g[esp], 0x88u, 4u);
    push(0x306decu, esi);
    push(0x306dedu, edi);
    g[edi] = p.read(0x306deeu, g[ecx]+0xcu, 4u);
    at(0x306df1u); g[esi] = g[edi]-1u;
    at(0x306df4u); f.logic(g[esi], 4u);
    at(0x306df6u); g[edx] = g[ecx]+0x10u;
    at(0x306df9u); g[eax] = g[edx];
    at(0x306dfbu);
    if (!f.sf) {
        g[ecx] = p.read(0x306dfdu, g[ebp]+8u, 4u);
        x[1] = p.read_vector(0x306e00u, g[ecx]+0x30u);
        x[2] = p.read_vector(0x306e04u, g[ecx]+0x20u);
        x[3] = p.read_vector(0x306e08u, g[ecx]+0x10u);
        x[4] = p.read_vector(0x306e0cu, g[ecx]);
        at(0x306e0fu); g[ecx] = g[esp]+0x10u;
        at(0x306e13u); g[ecx] = f.minus(g[ecx], g[edx], 4u);
        at(0x306e15u); g[esi] = f.increment(g[esi], 4u, false);
        do {
            x[0] = p.read_vector(0x306e16u, g[eax]);
            at(0x306e19u); x[5] = x[0];
            at(0x306e1cu); x[5] = _mm_shuffle_ps(x[5], x[0], 0xaau);
            at(0x306e20u); x[6] = x[2];
            at(0x306e23u); x[6] = mul(x[6], x[5]);
            at(0x306e26u); x[5] = x[0];
            at(0x306e29u); x[5] = _mm_shuffle_ps(x[5], x[0], 0x55u);
            at(0x306e2du); x[7] = x[3];
            at(0x306e30u); x[7] = mul(x[7], x[5]);
            at(0x306e33u); x[5] = x[0];
            at(0x306e36u); x[5] = _mm_shuffle_ps(x[5], x[0], 0u);
            at(0x306e3au); x[0] = x[4];
            at(0x306e3du); x[0] = mul(x[0], x[5]);
            at(0x306e40u); x[6] = add(x[6], x[1]);
            at(0x306e43u); x[0] = add(x[0], x[7]);
            at(0x306e46u); x[0] = add(x[0], x[6]);
            vector_store(0x306e49u, g[ecx]+g[eax], x[0]);
            at(0x306e4du); g[eax] = f.plus(g[eax], 0x10u, 4u);
            at(0x306e50u); g[esi] = f.increment(g[esi], 4u, true);
            at(0x306e51u);
        } while (!f.zf);
    }

    at(0x306e53u); f.logic(g[edi], 4u);
    p.store(0x306e55u, g[esp]+0xcu, 4u, 0x7f7fffffu);
    load_scalar(0x306e5du, 2u);
    p.store(0x306e63u, g[esp]+0xcu, 4u, 0xff7fffffu);
    load_scalar(0x306e6bu, 3u);
    at(0x306e71u); x[2] = _mm_shuffle_ps(x[2], x[2], 0u);
    at(0x306e75u); x[3] = _mm_shuffle_ps(x[3], x[3], 0u);
    at(0x306e79u);
    if (!f.zf && !f.sf) {
        at(0x306e7bu); g[ecx] = g[esp]+0x10u;
        at(0x306e7fu); g[eax] = g[edx];
        do {
            x[1] = p.read_vector(0x306e81u, g[ecx]);
            x[0] = p.read_vector(0x306e84u, g[eax]);
            at(0x306e87u); x[0] = _mm_shuffle_ps(x[0], x[0], 0xffu);
            at(0x306e8bu); x[4] = x[1];
            at(0x306e8eu); g[eax] = f.plus(g[eax], 0x10u, 4u);
            at(0x306e91u); g[ecx] = f.plus(g[ecx], 0x10u, 4u);
            at(0x306e94u); g[edi] = f.increment(g[edi], 4u, true);
            at(0x306e95u); x[4] = _mm_sub_ps(x[4], x[0]);
            at(0x306e98u); x[1] = add(x[1], x[0]);
            at(0x306e9bu); x[2] = _mm_min_ps(x[2], x[4]);
            at(0x306e9eu); x[3] = _mm_max_ps(x[3], x[1]);
            at(0x306ea1u);
        } while (!f.zf);
    }
    g[eax] = p.read(0x306ea3u, g[ebp]+0xcu, 4u);
    p.store(0x306ea6u, g[esp]+0xcu, 4u, g[eax]);
    load_scalar(0x306eaau, 0u);
    g[eax] = p.read(0x306eb0u, g[ebp]+0x10u, 4u);
    at(0x306eb3u); x[0] = _mm_shuffle_ps(x[0], x[0], 0u);
    g[edi] = p.pop(0x306eb7u);
    at(0x306eb8u); x[2] = _mm_sub_ps(x[2], x[0]);
    at(0x306ebbu); x[3] = add(x[3], x[0]);
    vector_store(0x306ebeu, g[eax], x[2]);
    vector_store(0x306ec1u, g[eax]+0x10u, x[3]);
    g[esi] = p.pop(0x306ec5u);
    at(0x306ec6u); g[esp] = g[ebp];
    g[ebp] = p.pop(0x306ec8u);
    p.ret(0x306ec9u, 12u);
}
}
