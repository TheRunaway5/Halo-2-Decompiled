#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_tu15_projectile_spin {

// FC9E0 turns the authored angular rate into a normalized axis and a
// per-tick sine/cosine pair, or clears spin below the original threshold.
template<bool Literal, class State>
void prepare(State &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &object = g[eax];
    auto &stack = g[esp];
    auto &x = state.xmm;
    auto &flags = state.flags;
    port.at(0xfc9e0u); stack = flags.minus(stack, 16u, 4u);
    native_raw_x87_detail::Scope fp{state};
    const auto at = [&](std::uint32_t pc) { fp.io([&] { port.at(pc); }); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        std::uint32_t value{};
        fp.io([&] { value = port.read(pc, address, width); });
        return value;
    };
    const auto save = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        fp.io([&] { port.store(pc, address, 4u, value); });
    };
    const auto publish = [&](std::uint32_t pc, std::uint32_t address, unsigned lane) {
        save(pc, address, std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(x[lane]))));
    };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) { return scalar(read(pc, address)); };
    const auto load = [&](std::uint32_t pc, std::uint32_t address) {
        const auto value = read(pc, address);
        fp.require_capacity(1);
        asm volatile("flds %0"::"m"(value):"memory","st");
    };
    const auto product = [&](std::uint32_t pc, std::uint32_t address) {
        const auto value = read(pc, address);
        asm volatile("fmuls %0"::"m"(value):"memory","st");
    };
    const auto store_flag = [&](std::uint32_t pc, bool enable) {
        const auto destination = object + 0x12cu;
        const auto before = read(pc, destination, 1u);
        auto after = flags;
        const auto value = after.logic(enable ? before | 0x10u : before & 0xefu, 1u);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver committed = [&](const auto &record) {
                flags = after;
                state.observe(record);
            };
            fp.io([&] { physics_step_detail::w(state.memory, committed, pc, destination, 1u, value); });
        } else {
            fp.io([&] { physics_step_detail::w(state.memory, state.observe, pc, destination, 1u, value); });
            flags = after;
        }
    };
    const auto finish = [&](std::uint32_t add_pc, std::uint32_t ret_pc) {
        at(add_pc); stack = flags.plus(stack, 16u, 4u);
        fp.io([&] { port.ret(ret_pc, 0); });
    };

    g[ecx] = read(0xfc9e3u, 0x4ecbd0u);
    g[edx] = read(0xfc9e9u, g[ecx] + 0x44u);
    at(0xfc9ecu); object = flags.logic(object & 0xffffu, 4u);
    at(0xfc9f1u); object *= 3u;
    object = read(0xfc9f4u, g[edx] + object * 4u + 8u);
    at(0xfc9f8u); g[ecx] = object + 0x94u;
    g[edx] = read(0xfc9feu, g[ecx]);
    save(0xfca00u, stack + 4u, g[edx]);
    g[edx] = read(0xfca04u, g[ecx] + 4u);
    g[ecx] = read(0xfca07u, g[ecx] + 8u);
    save(0xfca0au, stack + 12u, g[ecx]);
    load(0xfca0eu, stack + 12u);
    product(0xfca12u, stack + 12u);
    save(0xfca16u, stack + 8u, g[edx]);
    load(0xfca1au, stack + 8u);
    x[2] = sample(0xfca1eu, 0x46a0d0u);
    product(0xfca26u, stack + 8u);
    at(0xfca2au); asm volatile("faddp %%st,%%st(1)":::"memory","st");
    load(0xfca2cu, stack + 4u);
    product(0xfca30u, stack + 4u);
    at(0xfca34u); asm volatile("faddp %%st,%%st(1)":::"memory","st");
    at(0xfca36u); asm volatile("fsqrt":::"memory","st");
    at(0xfca38u);
    fp.store_single(0xfca38u, stack, false);

    at(0xfca3bu); asm volatile("fabs":::"memory","st");
    load(0xfca3du, 0x46a0ecu);
    at(0xfca43u);
    unsigned char carry, zero, parity;
    asm volatile("fcomip %%st(1),%%st; setb %0; sete %1; setp %2"
        :"=qm"(carry),"=qm"(zero),"=qm"(parity)::"cc","memory","st");
    flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(parity) << 2u));
    at(0xfca45u); asm volatile("fstp %%st(0)":::"memory","st");
    at(0xfca47u);
    if (flags.cf || flags.zf) {
        x[1] = sample(0xfca4du, stack);
        flags.scalar_compare(x[1], sample(0xfca52u, 0x46a180u), false);
        at(0xfca59u); x[0] = x[2];
        at(0xfca5cu); x[0] = _mm_div_ss(x[0], x[1]);
        at(0xfca60u); x[3] = x[0];
        x[3] = multiply(x[3], sample(0xfca63u, stack + 4u));
        publish(0xfca69u, stack + 4u, 3u);
        x[3] = sample(0xfca6fu, stack + 8u);
        at(0xfca75u); x[3] = multiply(x[3], x[0]);
        publish(0xfca79u, stack + 8u, 3u);
        x[3] = sample(0xfca7fu, stack + 12u);
        at(0xfca85u); x[3] = multiply(x[3], x[0]);
        publish(0xfca89u, stack + 12u, 3u);
        at(0xfca8fu);
        if (!flags.cf && !flags.zf) {
            flags.logic(read(0xfca91u, object + 0xc1u, 1u) & 1u, 1u);
            at(0xfca98u);
            if (flags.zf) {
                g[edx] = read(0xfca9au, 0x51df54u);
                load(0xfcaa0u, stack);
                product(0xfcaa3u, g[edx] + 4u);
                store_flag(0xfcaa6u, true);
                g[edx] = read(0xfcaadu, stack + 4u);
                at(0xfcab1u); g[ecx] = object + 0x158u;
                at(0xfcab7u);
                fp.require_capacity(1);
                asm volatile("fld %%st(0)":::"memory","st");
                save(0xfcab9u, g[ecx], g[edx]);
                at(0xfcabbu); asm volatile("fsin":::"memory","st");
                g[edx] = read(0xfcabdu, stack + 8u);
                save(0xfcac1u, g[ecx] + 4u, g[edx]);
                g[edx] = read(0xfcac4u, stack + 12u);
                save(0xfcac8u, g[ecx] + 8u, g[edx]);
                at(0xfcacbu); fp.store_single(0xfcacbu, object + 0x164u);
                at(0xfcad1u); asm volatile("fcos":::"memory","st");
                at(0xfcad3u); fp.store_single(0xfcad3u, object + 0x168u);
                finish(0xfcad9u, 0xfcadcu);
                return;
            }
        }
    }
    store_flag(0xfcaddu, false);
    at(0xfcae4u); x[0] = _mm_setzero_ps();
    publish(0xfcae7u, object + 0x164u, 0u);
    publish(0xfcaefu, object + 0x168u, 2u);
    finish(0xfcaf7u, 0xfcafau);
#else
    (void)state;
    throw std::runtime_error("Native projectile spin arithmetic backend unavailable");
#endif
}

} // namespace halo2::native_tu15_projectile_spin
