#pragma once

#include "physics/runtime/native_tu15_crt_divide.hpp"

namespace halo2::native_tu15_crt_integer {

// Signed quotient with the original in-place normalization of negative
// arguments and the final two-word negation.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void quotient_signed_64(State &state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto word = [&](std::uint32_t offset) {
        return physics_step_detail::r(state.memory, g[esp] + offset);
    };
    const auto load = [&](std::uint32_t site, unsigned reg, std::uint32_t offset) {
        at(site); g[reg] = word(offset);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site); native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto store = [&](std::uint32_t site, unsigned reg, std::uint32_t offset) {
        at(site); physics_step_detail::w(state.memory, state.observe, pc(site), g[esp] + offset, 4, g[reg]);
    };
    const auto normalize = [&](std::uint32_t base, std::uint32_t offset) {
        load(base, eax, offset + 4);
        at(base + 4); g[eax] = flags.logic(g[eax], 4);
        at(base + 6);
        if (flags.sf == flags.of) return;
        at(base + 8); g[edi] = flags.increment(g[edi], 4, false);
        load(base + 9, edx, offset);
        at(base + 13); g[eax] = flags.minus(0, g[eax], 4);
        at(base + 15); g[edx] = flags.minus(0, g[edx], 4);
        at(base + 17); g[eax] = flags.borrow(g[eax], 0, 4);
        store(base + 20, eax, offset + 4);
        store(base + 24, edx, offset);
    };

    push(0x32ae70u, edi);
    push(0x32ae71u, esi);
    push(0x32ae72u, ebx);
    at(0x32ae73u); g[edi] = flags.logic(0, 4);
    normalize(0x32ae75u, 0x10u);
    normalize(0x32ae91u, 0x18u);
    at(0x32aeadu); g[eax] = flags.logic(g[eax], 4);
    at(0x32aeafu);
    if (flags.zf) {
        load(0x32aeb1u, ecx, 0x18u);
        load(0x32aeb5u, eax, 0x14u);
        at(0x32aeb9u); g[edx] = flags.logic(0, 4);
        at(0x32aebbu); detail::unsigned_operation<true>(state, g[ecx]);
        at(0x32aebdu); g[ebx] = g[eax];
        load(0x32aebfu, eax, 0x10u);
        at(0x32aec3u); detail::unsigned_operation<true>(state, g[ecx]);
        at(0x32aec5u); g[edx] = g[ebx];
        at(0x32aec7u);
    } else {
        at(0x32aec9u); g[ebx] = g[eax];
        load(0x32aecbu, ecx, 0x18u);
        load(0x32aecfu, edx, 0x14u);
        load(0x32aed3u, eax, 0x10u);
        do {
            at(0x32aed7u); g[ebx] = detail::shift_lower_word(flags, g[ebx]);
            at(0x32aed9u); g[ecx] = detail::rotate_right_through_carry(flags, g[ecx]);
            at(0x32aedbu); g[edx] = detail::shift_lower_word(flags, g[edx]);
            at(0x32aeddu); g[eax] = detail::rotate_right_through_carry(flags, g[eax]);
            at(0x32aedfu); g[ebx] = flags.logic(g[ebx], 4);
            at(0x32aee1u);
        } while (!flags.zf);
        at(0x32aee3u); detail::unsigned_operation<true>(state, g[ecx]);
        at(0x32aee5u); g[esi] = g[eax];
        at(0x32aee7u); detail::unsigned_operation<false>(state, word(0x1cu));
        at(0x32aeebu); g[ecx] = g[eax];
        load(0x32aeedu, eax, 0x18u);
        at(0x32aef1u); detail::unsigned_operation<false>(state, g[esi]);
        at(0x32aef3u); g[edx] = flags.plus(g[edx], g[ecx], 4);
        at(0x32aef5u);
        bool correct = flags.cf;
        if (!correct) {
            at(0x32aef7u); flags.minus(g[edx], word(0x14u), 4);
            at(0x32aefbu); correct = !flags.cf && !flags.zf;
            if (!correct) {
                at(0x32aefdu);
                if (!flags.cf) {
                    at(0x32aeffu); flags.minus(g[eax], word(0x10u), 4);
                    at(0x32af03u); correct = !flags.cf && !flags.zf;
                }
            }
        }
        if (correct) {
            at(0x32af05u); g[esi] = flags.increment(g[esi], 4, true);
        }
        at(0x32af06u); g[edx] = flags.logic(0, 4);
        at(0x32af08u); g[eax] = g[esi];
    }

    at(0x32af0au); g[edi] = flags.increment(g[edi], 4, true);
    at(0x32af0bu);
    if (flags.zf) {
        at(0x32af0du); g[edx] = flags.minus(0, g[edx], 4);
        at(0x32af0fu); g[eax] = flags.minus(0, g[eax], 4);
        at(0x32af11u); g[edx] = flags.borrow(g[edx], 0, 4);
    }
    g[ebx] = port.pop(pc(0x32af14u));
    g[esi] = port.pop(pc(0x32af15u));
    g[edi] = port.pop(pc(0x32af16u));
    port.ret(pc(0x32af17u), 16);
}

} // namespace halo2::native_tu15_crt_integer
