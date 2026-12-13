#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_tu15_dominant_axis {

// 123210 / 121F70 rank the absolute components of a plane. The original reloads
// the binary32 spills and resolves ties in favor of Z, then Y.
template<bool Literal, std::uint32_t Entry = 0x123210u, class State>
void select(State &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace native_object_tick_detail::boundary;
    auto &normal = state.gp[eax];
    auto &stack = state.gp[esp];
    auto &flags = state.flags;
    auto &x = state.xmm;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    const auto site = [](std::uint32_t pc) { return Entry + (pc - 0x123210u); };
    port.at(Entry); stack = flags.minus(stack, 12u, 4);
    native_raw_x87_detail::Scope fp{state};
    const auto at = [&](std::uint32_t pc) { fp.io([&] { port.at(site(pc)); }); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address) {
        std::uint32_t word{};
        fp.io([&] { word = port.read(site(pc), address, 4); });
        return word;
    };
    const auto load = [&](std::uint32_t pc, std::uint32_t address) {
        const auto word = read(pc, address);
        fp.require_capacity(1);
        asm volatile("flds %0"::"m"(word):"memory","st");
    };
    const auto absolute = [&](std::uint32_t pc) {
        at(pc);
        asm volatile("fabs":::"memory","st");
    };
    const auto spill = [&](std::uint32_t pc, std::uint32_t destination) {
        at(pc);
        fp.store_single(site(pc), destination);
    };
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(std::bit_cast<float>(read(pc, address)));
    };

    load(0x123213u, normal);
    absolute(0x123215u);
    spill(0x123217u, stack + 8u);
    load(0x12321bu, normal + 4u);
    x[0] = scalar(0x12321eu, stack + 8u);
    absolute(0x123224u);
    spill(0x123226u, stack + 4u);
    load(0x12322au, normal + 8u);
    absolute(0x12322du);
    spill(0x12322fu, stack);

    load(0x123232u, stack + 4u);
    load(0x123236u, stack);
    at(0x123239u);
    unsigned char carry, zero, parity;
    asm volatile("fcomip %%st(1),%%st; setb %0; sete %1; setp %2"
        :"=qm"(carry),"=qm"(zero),"=qm"(parity)::"cc","memory","st");
    flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(parity) << 2u));
    at(0x12323bu);
    asm volatile("fstp %%st(0)":::"memory","st");
    at(0x12323du);
    if (!flags.cf) {
        x[1] = scalar(0x12323fu, stack);
        at(0x123244u); flags.scalar_compare(x[1], x[0], false);
        at(0x123247u);
    }
    const auto finish = [&](std::uint32_t add_pc, std::uint32_t ret_pc) {
        at(add_pc); stack = flags.plus(stack, 12u, 4);
        fp.io([&] { port.ret(site(ret_pc), 0); });
    };
    if (!flags.cf) {
        at(0x123249u); state.set(eax, 2u, 2u);
        finish(0x12324du, 0x123250u);
        return;
    }
    x[1] = scalar(0x123251u, stack + 4u);
    at(0x123257u); flags.scalar_compare(x[1], x[0], false);
    at(0x12325au);
    if (flags.cf) {
        at(0x123264u); state.set(eax, flags.logic(0, 2), 2u);
        finish(0x123267u, 0x12326au);
    } else {
        at(0x12325cu); state.set(eax, 1u, 2u);
        finish(0x123260u, 0x123263u);
    }
#else
    (void)state;
    throw std::runtime_error("Native dominant axis arithmetic backend unavailable");
#endif
}

} // namespace halo2::native_tu15_dominant_axis
