#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

#include <stdexcept>

namespace halo2::native_bsp_surface_unproject {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// The selected axes preserve the authored 2D winding. Recover the missing
// component on the source plane unless its normal is too small on that axis.
template<bool Literal, class State>
void run(State &s) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{s, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &xmm = s.xmm;
    const auto scalar = [](std::uint32_t bits) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) {
        return scalar(p.read(pc, address, 4u));
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address) {
        p.store(pc, address, 4u, static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(xmm[0]))));
    };

    g[ecx] = p.read(0x123150u, g[esp] + 4u, 1u);
    p.at(0x123155u); g[esi] = sx16(g[esi]);
    p.at(0x123158u); g[ecx] += g[esi] * 2u;
    p.at(0x12315bu); g[ecx] *= 3u;
    p.at(0x12315eu); g[ecx] = flags.shift(g[ecx], 1u, 4u);
    s.set(edx, p.read(0x123160u, 0x44ac8cu + g[ecx], 2u), 2u);
    s.set(ecx, p.read(0x123167u, 0x44ac8eu + g[ecx], 2u), 2u);
    p.at(0x12316eu); g[edx] = sx16(g[edx]);
    p.at(0x123171u); native_crt_stack::push(s, 0x123171u, g[ebp]);
    g[ebp] = p.read(0x123172u, g[edi], 4u);
    p.at(0x123174u); g[edx] = flags.shift(g[edx], 2u, 4u);
    p.store(0x123177u, g[edx] + g[eax], 4u, g[ebp]);
    g[ebp] = p.read(0x12317au, g[edi] + 4u, 4u);
    p.at(0x12317du); g[ecx] = sx16(g[ecx]);
    p.at(0x123180u); g[ecx] = flags.shift(g[ecx], 2u, 4u);
    p.store(0x123183u, g[ecx] + g[eax], 4u, g[ebp]);
    g[ebp] = p.pop(0x123186u);

    {
        native_raw_x87_detail::Scope fp{s};
        const auto load = [&](std::uint32_t pc, std::uint32_t address) {
            std::uint32_t bits;
            fp.io([&] { bits = p.read(pc, address, 4u); });
            fp.require_capacity(1u);
            asm volatile("flds %0"::"m"(bits):"memory","st");
        };
        load(0x123187u, g[ebx] + g[esi] * 4u);
        fp.io([&] { p.at(0x12318au); });
        asm volatile("fabs":::"memory","st");
        load(0x12318cu, 0x46a0ecu);
        fp.io([&] { p.at(0x123192u); });
        unsigned char carry, zero, parity;
        asm volatile("fcomip %%st(1),%%st;setb %0;sete %1;setp %2"
            :"=qm"(carry),"=qm"(zero),"=qm"(parity)::"memory","cc","st");
        flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(parity) << 2u));
        fp.io([&] { p.at(0x123194u); });
        asm volatile("fstp %%st(0)":::"memory","st");
    }
    p.at(0x123196u);
    if (!flags.cf && !flags.zf) {
        p.at(0x123198u); xmm[0] = _mm_setzero_ps();
        store(0x12319bu, g[eax] + g[esi] * 4u);
        p.ret(0x1231a0u, 4u);
        return;
    }

    xmm[1] = sample(0x1231a3u, g[ebx] + g[edx]);
    xmm[1] = _mm_mul_ss(xmm[1], sample(0x1231a8u, g[edi]));
    xmm[0] = sample(0x1231acu, g[ebx] + 0xcu);
    p.at(0x1231b1u); xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
    xmm[1] = sample(0x1231b5u, g[ecx] + g[ebx]);
    xmm[1] = _mm_mul_ss(xmm[1], sample(0x1231bau, g[edi] + 4u));
    p.at(0x1231bfu); xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
    xmm[0] = _mm_div_ss(xmm[0], sample(0x1231c3u, g[ebx] + g[esi] * 4u));
    store(0x1231c8u, g[eax] + g[esi] * 4u);
    p.ret(0x1231cdu, 4u);
}
#else
template<bool Literal, class State>
void run(State &) {
    throw std::runtime_error("Native BSP surface projection arithmetic backend unavailable");
}
#endif
}
