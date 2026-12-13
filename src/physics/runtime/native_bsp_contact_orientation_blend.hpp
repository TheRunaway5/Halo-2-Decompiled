#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_bsp_contact_orientation_blend {

// Blend direct orientation components or their cyclic representation while
// retaining the original conversion handoffs and half-turn comparison.
template<bool Literal, class State, class Convert, class Restore>
void blend(State &state, Convert convert, Restore restore) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    native_raw_x87_detail::Scope fp{state};
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    auto &stack = g[esp];
    const auto at = [&](std::uint32_t pc) { fp.io([&] { port.at(pc); }); };
    const auto word = [&](std::uint32_t pc, std::uint32_t address) {
        std::uint32_t value{};
        fp.io([&] { value = port.read(pc, address, 4u); });
        return value;
    };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) { return scalar(word(pc, address)); };
    const auto save = [&](std::uint32_t pc, std::uint32_t address) {
        const auto value = std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[0]));
        fp.io([&] { port.store(pc, address, 4u, value); });
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        fp.io([&] { port.at(pc); native_crt_stack::push(state, pc, value); });
    };
    const auto finish = [&](std::uint32_t copy, std::uint32_t pop, std::uint32_t add_stack, std::uint32_t ret) {
        at(copy); g[eax] = g[edi];
        fp.io([&] { g[ebx] = port.pop(pop); });
        at(add_stack); stack = flags.plus(stack, 0x24u, 4u);
        fp.io([&] { port.ret(ret, 0u); });
    };
    const auto blend_pair = [&](std::uint32_t low, std::uint32_t high, std::uint32_t sum) {
        at(low); x[0] = multiply(x[0], x[4]);
        at(high); x[1] = multiply(x[1], x[5]);
        at(sum); x[0] = add(x[0], x[1]);
    };

    x[6] = sample(0x134730u, 0x46a0d0u);
    at(0x134738u); stack = flags.minus(stack, 0x24u, 4u);
    push(0x13473bu, g[ebx]);
    at(0x13473cu); g[ebx] = g[eax];
    at(0x13473eu); flags.logic(g[ebx] & 1u, 1u);
    at(0x134741u); x[4] = x[6];
    at(0x134744u); x[4] = subtract(x[4], x[5]);
    at(0x134748u);
    if (flags.zf) {
        x[0] = sample(0x134816u, g[ecx]);
        x[1] = sample(0x13481au, g[esi]);
        blend_pair(0x13481eu, 0x134822u, 0x134826u);
        save(0x13482au, g[edi]);
        x[0] = sample(0x13482eu, g[ecx] + 4u);
        x[1] = sample(0x134833u, g[esi] + 4u);
        blend_pair(0x134838u, 0x13483cu, 0x134840u);
        save(0x134844u, g[edi] + 4u);
        x[0] = sample(0x134849u, g[ecx] + 8u);
        x[1] = sample(0x13484eu, g[esi] + 8u);
        blend_pair(0x134853u, 0x134857u, 0x13485bu);
        save(0x13485fu, g[edi] + 8u);
        finish(0x134864u, 0x134866u, 0x134867u, 0x13486au);
        return;
    }

    at(0x13474eu); g[edx] = stack + 4u;
    push(0x134752u, 0x134757u);
    fp.child([&] { convert(state); });
    at(0x134757u); g[edx] = stack + 0x10u;
    at(0x13475bu); g[ecx] = g[esi];
    push(0x13475du, 0x134762u);
    fp.child([&] { convert(state); });

    const auto first = word(0x134762u, stack + 4u);
    fp.require_capacity(1);
    asm volatile("flds %0" :: "m"(first) : "memory", "st");
    const auto second = word(0x134766u, stack + 0x10u);
    asm volatile("fsubs %0" :: "m"(second) : "memory", "st");
    at(0x13476au); asm volatile("fabs" ::: "memory", "st");
    const auto threshold = word(0x13476cu, 0x46a0ccu);
    fp.require_capacity(1);
    asm volatile("flds %0" :: "m"(threshold) : "memory", "st");
    at(0x134772u); asm volatile("fxch %%st(1)" ::: "memory", "st", "st(1)");
    at(0x134774u);
    unsigned char carry, zero, parity;
    asm volatile("fcomip %%st(1),%%st; setb %0; sete %1; setp %2"
        : "=qm"(carry), "=qm"(zero), "=qm"(parity) :: "cc", "memory", "st");
    flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(parity) << 2u));
    at(0x134776u); asm volatile("fstp %%st(0)" ::: "memory", "st");
    at(0x134778u);
    if (flags.cf || flags.zf) {
        at(0x134781u); g[eax] = flags.logic(0u, 4u);
    } else {
        at(0x13477au); g[eax] = 1u;
        at(0x13477fu);
    }

    x[0] = sample(0x134783u, stack + 4u);
    x[1] = sample(0x134789u, stack + 0x10u);
    at(0x13478fu); g[ebx] = flags.right(g[ebx], 1u, 4u, false);
    at(0x134791u); g[ebx] = flags.logic(g[ebx] & 1u, 4u);
    at(0x134794u); flags.minus(g[eax], g[ebx], 4u);
    at(0x134796u);
    if (!flags.zf) {
        at(0x134798u); flags.scalar_compare(x[1], x[0], false);
        at(0x13479bu);
        if (flags.cf || flags.zf) {
            at(0x1347a3u); x[1] = add(x[1], x[6]);
        } else {
            at(0x13479du); x[0] = add(x[0], x[6]);
            at(0x1347a1u);
        }
    }
    blend_pair(0x1347a7u, 0x1347abu, 0x1347afu);
    at(0x1347b3u); flags.scalar_compare(x[0], x[6], false);
    save(0x1347b6u, stack + 0x1cu);
    at(0x1347bcu);
    if (!flags.cf && !flags.zf) {
        at(0x1347beu); x[0] = subtract(x[0], x[6]);
        save(0x1347c2u, stack + 0x1cu);
    }
    x[0] = sample(0x1347c8u, stack + 8u);
    x[1] = sample(0x1347ceu, stack + 0x14u);
    blend_pair(0x1347d4u, 0x1347d8u, 0x1347dcu);
    x[1] = sample(0x1347e0u, stack + 0x18u);
    save(0x1347e6u, stack + 0x20u);
    x[0] = sample(0x1347ecu, stack + 0xcu);
    blend_pair(0x1347f2u, 0x1347f6u, 0x1347fau);
    at(0x1347feu); g[ecx] = g[edi];
    at(0x134800u); g[edx] = stack + 0x1cu;
    save(0x134804u, stack + 0x24u);
    push(0x13480au, 0x13480fu);
    fp.child([&] { restore(state); });
    finish(0x13480fu, 0x134811u, 0x134812u, 0x134815u);
}

} // namespace halo2::native_bsp_contact_orientation_blend
