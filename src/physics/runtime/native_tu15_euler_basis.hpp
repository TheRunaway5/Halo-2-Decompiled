#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_tu15_euler_basis {

// 120920 extracts the two caller-facing basis rows from the complete Euler
// transform. It keeps the source's scratch aliases through the child call.
template<bool Literal, class State, class Child>
void extract(State &state, Child transform) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &stack = g[esp];
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };
    p.at(0x120920u); stack = state.flags.minus(stack, 0x34u, 4u);
    push(0x120923u, g[esi]);
    g[esi] = p.read(0x120924u, g[eax] + 8u, 4u);
    push(0x120927u, g[esi]);
    g[esi] = p.read(0x120928u, g[eax] + 4u, 4u);
    g[eax] = p.read(0x12092bu, g[eax], 4u);
    push(0x12092du, g[esi]);
    push(0x12092eu, g[eax]);
    p.at(0x12092fu); g[eax] = stack + 0x10u;
    push(0x120933u, 0x120938u);
    transform(state);
    g[eax] = p.read(0x120938u, stack + 8u, 4u);
    p.store(0x12093cu, g[edx], 4u, g[eax]);
    g[eax] = p.read(0x12093eu, stack + 12u, 4u);
    p.store(0x120942u, g[edx] + 4u, 4u, g[eax]);
    g[eax] = p.read(0x120945u, stack + 16u, 4u);
    p.store(0x120949u, g[edx] + 8u, 4u, g[eax]);
    g[edx] = p.read(0x12094cu, stack + 0x20u, 4u);
    g[eax] = p.read(0x120950u, stack + 0x24u, 4u);
    p.store(0x120954u, g[ecx], 4u, g[edx]);
    g[edx] = p.read(0x120956u, stack + 0x28u, 4u);
    p.store(0x12095au, g[ecx] + 4u, 4u, g[eax]);
    p.store(0x12095du, g[ecx] + 8u, 4u, g[edx]);
    g[esi] = p.pop(0x120960u);
    p.at(0x120961u); stack = state.flags.plus(stack, 0x34u, 4u);
    p.ret(0x120964u, 0u);
}

// 1447E0 builds the Euler transform with the source's mix of extended
// trigonometric operations and rounded scalar products.
template<bool Literal, class State>
void build(State &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &x = state.xmm;
    auto &stack = state.gp[esp];
    auto &output = state.gp[eax];
    port.at(0x1447e0u); stack = state.flags.minus(stack, 12u, 4u);
    native_raw_x87_detail::Scope fp{state};
    const auto at = [&](std::uint32_t pc) { fp.io([&] { port.at(pc); }); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address) {
        std::uint32_t value{};
        fp.io([&] { value = port.read(pc, address, 4u); });
        return value;
    };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) { return scalar(read(pc, address)); };
    const auto load = [&](std::uint32_t pc, unsigned offset) {
        const auto value = read(pc, stack + offset);
        fp.require_capacity(1);
        asm volatile("flds %0"::"m"(value):"memory","st");
    };
    const auto product = [&](std::uint32_t pc, unsigned offset) {
        const auto value = read(pc, stack + offset);
        asm volatile("fmuls %0"::"m"(value):"memory","st");
    };
    const auto spill = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        fp.store_single(pc, address);
    };
    const auto publish = [&](std::uint32_t pc, unsigned offset, unsigned lane) {
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(x[lane])));
        fp.io([&] { port.store(pc, output + offset, 4u, bits); });
    };

    load(0x1447e3u, 0x18u);
    x[2] = sample(0x1447e7u, 0x46a0d0u);
    at(0x1447efu); asm volatile("fcos":::"memory","st");
    publish(0x1447f1u, 0u, 2u);
    spill(0x1447f5u, stack + 4u);
    load(0x1447f9u, 0x18u);
    x[3] = sample(0x1447fdu, stack + 4u);
    at(0x144803u); asm volatile("fsin":::"memory","st");
    spill(0x144805u, stack + 8u);
    load(0x144809u, 0x14u);
    x[4] = sample(0x14480du, stack + 8u);
    at(0x144813u); asm volatile("fcos":::"memory","st");
    spill(0x144815u, stack + 0x18u);
    load(0x144819u, 0x14u);
    at(0x14481du); asm volatile("fsin":::"memory","st");
    spill(0x14481fu, stack);
    load(0x144822u, 0x10u);
    x[0] = sample(0x144826u, stack);
    at(0x14482bu); asm volatile("fcos":::"memory","st");
    at(0x14482du); x[1] = x[0];
    at(0x144830u); x[0] = multiply(x[0], x[4]);
    at(0x144834u); x[7] = x[0];
    at(0x144837u); x[1] = multiply(x[1], x[3]);
    spill(0x14483bu, stack + 0x14u);
    load(0x14483fu, 0x10u);
    x[2] = sample(0x144843u, stack + 0x14u);
    at(0x144849u); asm volatile("fsin":::"memory","st");
    at(0x14484bu); x[7] = multiply(x[7], x[2]);
    spill(0x14484fu, stack + 0x10u);
    x[5] = sample(0x144853u, stack + 0x10u);
    load(0x144859u, 0x14u);
    product(0x14485du, 0x18u);
    at(0x144861u); x[6] = x[5];
    at(0x144864u); x[6] = multiply(x[6], x[3]);
    at(0x144868u); x[6] = subtract(x[6], x[7]);
    publish(0x14486cu, 8u, 6u);
    spill(0x144871u, output + 4u);
    load(0x144874u, 0x10u);
    at(0x144878u); x[6] = x[1];
    product(0x14487bu, 0x18u);
    at(0x14487fu); x[6] = multiply(x[6], x[2]);
    at(0x144883u); x[7] = x[5];
    at(0x144886u); x[7] = multiply(x[7], x[4]);
    at(0x14488au); x[6] = add(x[6], x[7]);
    at(0x14488eu); asm volatile("fchs":::"memory","st");
    publish(0x144890u, 12u, 6u);
    spill(0x144895u, output + 16u);
    at(0x144898u); x[6] = x[2];
    at(0x14489bu); x[2] = multiply(x[2], x[4]);
    at(0x14489fu); x[1] = multiply(x[1], x[5]);
    at(0x1448a3u); x[2] = subtract(x[2], x[1]);
    at(0x1448a7u); x[0] = multiply(x[0], x[5]);
    at(0x1448abu); x[6] = multiply(x[6], x[3]);
    at(0x1448afu); x[0] = add(x[0], x[6]);
    publish(0x1448b3u, 20u, 0u);
    at(0x1448b8u); x[0] = _mm_setzero_ps();
    at(0x1448bbu); x[1] = x[0];
    x[1] = subtract(x[1], sample(0x1448beu, stack));
    publish(0x1448c3u, 28u, 1u);
    x[1] = sample(0x1448c8u, stack + 0x18u);
    publish(0x1448ceu, 24u, 2u);
    at(0x1448d3u); x[2] = x[1];
    at(0x1448d6u); x[2] = multiply(x[2], x[4]);
    at(0x1448dau); x[4] = x[0];
    at(0x1448ddu); x[4] = subtract(x[4], x[2]);
    at(0x1448e1u); x[1] = multiply(x[1], x[3]);
    publish(0x1448e5u, 32u, 4u);
    publish(0x1448eau, 36u, 1u);
    publish(0x1448efu, 40u, 0u);
    publish(0x1448f4u, 44u, 0u);
    publish(0x1448f9u, 48u, 0u);
    at(0x1448feu); stack = state.flags.plus(stack, 12u, 4u);
    fp.io([&] { port.ret(0x144901u, 12u); });
#else
    (void)state;
    throw std::runtime_error("Native Euler basis arithmetic backend unavailable");
#endif
}

} // namespace halo2::native_tu15_euler_basis
