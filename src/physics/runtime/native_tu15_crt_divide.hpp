#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_integer {
namespace detail {

// The next instruction callback sees even the flags the ISA leaves
// undefined. Capture the host x86 instruction's result as well as CF/OF.
template<bool Divide, class State>
void unsigned_operation(State &state, std::uint32_t operand) {
    using namespace native_object_tick_detail::boundary;
    auto &lo = state.gp[eax];
    auto &hi = state.gp[edx];
    auto &flags = state.flags;
    if constexpr (Divide) {
        if (hi >= operand) {
            state.quotient(operand, false);
            return;
        }
    }
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned char overflow;
    if constexpr (Divide) {
        asm volatile("addb $127,%%al;sahf;movl %[input],%%eax;divl %[operand];"
                     "movl %%eax,%[low];seto %[overflow];lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "+&d"(hi), [low] "=&r"(lo), [overflow] "=&q"(overflow)
                     : [input] "r"(lo), [operand] "r"(operand) : "cc");
    } else {
        asm volatile("addb $127,%%al;sahf;movl %[input],%%eax;mull %[operand];"
                     "movl %%eax,%[low];seto %[overflow];lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "=&d"(hi), [low] "=&r"(lo), [overflow] "=&q"(overflow)
                     : [input] "r"(lo), [operand] "r"(operand) : "cc");
    }
    flags.load((seed & 0xd5u) | (unsigned(overflow) << 11u));
#else
    if constexpr (Divide) state.quotient(operand, false);
    else {
        const auto product = std::uint64_t(lo) * operand;
        lo = std::uint32_t(product);
        hi = std::uint32_t(product >> 32u);
        flags.cf = flags.of = hi != 0;
    }
#endif
}

template<class Flags>
std::uint32_t rotate_right_through_carry(Flags &flags, std::uint32_t value) {
    const auto result = (value >> 1u) | (std::uint32_t(flags.cf) << 31u);
    flags.cf = (value & 1u) != 0;
    flags.of = ((result >> 31u) ^ (result >> 30u)) & 1u;
    return result;
}

template<class Flags>
std::uint32_t shift_lower_word(Flags &flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned char overflow;
    asm volatile("addb $127,%%al;sahf;shrl $1,%1;seto %2;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "+&r"(value), "=&q"(overflow) :: "cc");
    flags.load((seed & 0xd5u) | (unsigned(overflow) << 11u));
    return value;
#else
    return flags.right(value, 1, 4, false);
#endif
}

} // namespace detail

// The quotient-only entry preserves EBX and ESI and drops four input words.
// It leaves the normalization and quotient correction visible to observers.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void quotient_unsigned_64(State &state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto word = [&](std::uint32_t offset) {
        return physics_step_detail::r(state.memory, g[esp] + offset);
    };
    const auto load = [&](std::uint32_t site, unsigned reg, std::uint32_t offset) {
        port.at(pc(site)); g[reg] = word(offset);
    };
    const auto move = [&](std::uint32_t site, unsigned dest, unsigned src) {
        port.at(pc(site)); g[dest] = g[src];
    };

    port.at(pc(0x32ae00u)); native_crt_stack::push(state, pc(0x32ae00u), g[ebx]);
    port.at(pc(0x32ae01u)); native_crt_stack::push(state, pc(0x32ae01u), g[esi]);
    load(0x32ae02u, eax, 0x18u);
    port.at(pc(0x32ae06u)); g[eax] = flags.logic(g[eax], 4);
    port.at(pc(0x32ae08u));
    if (flags.zf) {
        load(0x32ae0au, ecx, 0x14u);
        load(0x32ae0eu, eax, 0x10u);
        port.at(pc(0x32ae12u)); g[edx] = flags.logic(0, 4);
        port.at(pc(0x32ae14u)); detail::unsigned_operation<true>(state, g[ecx]);
        move(0x32ae16u, ebx, eax);
        load(0x32ae18u, eax, 0xcu);
        port.at(pc(0x32ae1cu)); detail::unsigned_operation<true>(state, g[ecx]);
        move(0x32ae1eu, edx, ebx);
        port.at(pc(0x32ae20u));
    } else {
        move(0x32ae22u, ecx, eax);
        load(0x32ae24u, ebx, 0x14u);
        load(0x32ae28u, edx, 0x10u);
        load(0x32ae2cu, eax, 0xcu);
        do {
            port.at(pc(0x32ae30u)); g[ecx] = detail::shift_lower_word(flags, g[ecx]);
            port.at(pc(0x32ae32u)); g[ebx] = detail::rotate_right_through_carry(flags, g[ebx]);
            port.at(pc(0x32ae34u)); g[edx] = detail::shift_lower_word(flags, g[edx]);
            port.at(pc(0x32ae36u)); g[eax] = detail::rotate_right_through_carry(flags, g[eax]);
            port.at(pc(0x32ae38u)); g[ecx] = flags.logic(g[ecx], 4);
            port.at(pc(0x32ae3au));
        } while (!flags.zf);
        port.at(pc(0x32ae3cu)); detail::unsigned_operation<true>(state, g[ebx]);
        move(0x32ae3eu, esi, eax);
        port.at(pc(0x32ae40u)); detail::unsigned_operation<false>(state, word(0x18u));
        move(0x32ae44u, ecx, eax);
        load(0x32ae46u, eax, 0x14u);
        port.at(pc(0x32ae4au)); detail::unsigned_operation<false>(state, g[esi]);
        port.at(pc(0x32ae4cu)); g[edx] = flags.plus(g[edx], g[ecx], 4);
        port.at(pc(0x32ae4eu));
        bool correct = flags.cf;
        if (!correct) {
            port.at(pc(0x32ae50u)); flags.minus(g[edx], word(0x10u), 4);
            port.at(pc(0x32ae54u)); correct = !flags.cf && !flags.zf;
            if (!correct) {
                port.at(pc(0x32ae56u));
                if (!flags.cf) {
                    port.at(pc(0x32ae58u)); flags.minus(g[eax], word(0xcu), 4);
                    port.at(pc(0x32ae5cu)); correct = !flags.cf && !flags.zf;
                }
            }
        }
        if (correct) {
            port.at(pc(0x32ae5eu)); g[esi] = flags.increment(g[esi], 4, true);
        }
        port.at(pc(0x32ae5fu)); g[edx] = flags.logic(0, 4);
        move(0x32ae61u, eax, esi);
    }
    g[esi] = port.pop(pc(0x32ae63u));
    g[ebx] = port.pop(pc(0x32ae64u));
    port.ret(pc(0x32ae65u), 0x10u);
}

// Quotient returns in EDX:EAX and remainder in EBX:ECX. The callee drops
// four input words. Keep the normalization and product correction visible
// to the same original instruction observers as other CRT leaves.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void divide_unsigned_64(State &state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto word = [&](std::uint32_t offset) {
        return physics_step_detail::r(state.memory, g[esp] + offset);
    };
    const auto load = [&](std::uint32_t site, unsigned reg, std::uint32_t offset) {
        port.at(pc(site)); g[reg] = word(offset);
    };
    const auto move = [&](std::uint32_t site, unsigned dest, unsigned src) {
        port.at(pc(site)); g[dest] = g[src];
    };

    port.at(pc(0x3322a0u)); native_crt_stack::push(state, pc(0x3322a0u), g[esi]);
    load(0x3322a1u, eax, 0x14u);
    port.at(pc(0x3322a5u)); g[eax] = flags.logic(g[eax], 4);
    port.at(pc(0x3322a7u));
    if (flags.zf) {
        load(0x3322a9u, ecx, 0x10u);
        load(0x3322adu, eax, 0xcu);
        port.at(pc(0x3322b1u)); g[edx] = flags.logic(0, 4);
        port.at(pc(0x3322b3u)); detail::unsigned_operation<true>(state, g[ecx]);
        move(0x3322b5u, ebx, eax);
        load(0x3322b7u, eax, 8u);
        port.at(pc(0x3322bbu)); detail::unsigned_operation<true>(state, g[ecx]);
        move(0x3322bdu, esi, eax);
        move(0x3322bfu, eax, ebx);
        port.at(pc(0x3322c1u)); detail::unsigned_operation<false>(state, word(0x10u));
        move(0x3322c5u, ecx, eax);
        move(0x3322c7u, eax, esi);
        port.at(pc(0x3322c9u)); detail::unsigned_operation<false>(state, word(0x10u));
        port.at(pc(0x3322cdu)); g[edx] = flags.plus(g[edx], g[ecx], 4);
        port.at(pc(0x3322cfu));
    } else {
        move(0x3322d1u, ecx, eax);
        load(0x3322d3u, ebx, 0x10u);
        load(0x3322d7u, edx, 0xcu);
        load(0x3322dbu, eax, 8u);
        do {
            port.at(pc(0x3322dfu)); g[ecx] = detail::shift_lower_word(flags, g[ecx]);
            port.at(pc(0x3322e1u)); g[ebx] = detail::rotate_right_through_carry(flags, g[ebx]);
            port.at(pc(0x3322e3u)); g[edx] = detail::shift_lower_word(flags, g[edx]);
            port.at(pc(0x3322e5u)); g[eax] = detail::rotate_right_through_carry(flags, g[eax]);
            port.at(pc(0x3322e7u)); g[ecx] = flags.logic(g[ecx], 4);
            port.at(pc(0x3322e9u));
        } while (!flags.zf);
        port.at(pc(0x3322ebu)); detail::unsigned_operation<true>(state, g[ebx]);
        move(0x3322edu, esi, eax);
        port.at(pc(0x3322efu)); detail::unsigned_operation<false>(state, word(0x14u));
        move(0x3322f3u, ecx, eax);
        load(0x3322f5u, eax, 0x10u);
        port.at(pc(0x3322f9u)); detail::unsigned_operation<false>(state, g[esi]);
        port.at(pc(0x3322fbu)); g[edx] = flags.plus(g[edx], g[ecx], 4);
        port.at(pc(0x3322fdu));
        bool correct = flags.cf;
        if (!correct) {
            port.at(pc(0x3322ffu)); flags.minus(g[edx], word(0xcu), 4);
            port.at(pc(0x332303u)); correct = !flags.cf && !flags.zf;
            if (!correct) {
                port.at(pc(0x332305u));
                if (!flags.cf) {
                    port.at(pc(0x332307u)); flags.minus(g[eax], word(8u), 4);
                    port.at(pc(0x33230bu)); correct = !flags.cf && !flags.zf;
                }
            }
        }
        if (correct) {
            port.at(pc(0x33230du)); g[esi] = flags.increment(g[esi], 4, true);
            port.at(pc(0x33230eu)); g[eax] = flags.minus(g[eax], word(0x10u), 4);
            port.at(pc(0x332312u)); g[edx] = flags.borrow(g[edx], word(0x14u), 4);
        }
        port.at(pc(0x332316u)); g[ebx] = flags.logic(0, 4);
    }

    port.at(pc(0x332318u)); g[eax] = flags.minus(g[eax], word(8u), 4);
    port.at(pc(0x33231cu)); g[edx] = flags.borrow(g[edx], word(0xcu), 4);
    port.at(pc(0x332320u)); g[edx] = flags.minus(0, g[edx], 4);
    port.at(pc(0x332322u)); g[eax] = flags.minus(0, g[eax], 4);
    port.at(pc(0x332324u)); g[edx] = flags.borrow(g[edx], 0, 4);
    move(0x332327u, ecx, edx);
    move(0x332329u, edx, ebx);
    move(0x33232bu, ebx, ecx);
    move(0x33232du, ecx, eax);
    move(0x33232fu, eax, esi);
    g[esi] = port.pop(pc(0x332331u));
    port.ret(pc(0x332332u), 0x10u);
}

} // namespace halo2::native_tu15_crt_integer
