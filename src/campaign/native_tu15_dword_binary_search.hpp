#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_dword_binary_search {

template<SourcePhysicsContactImage Image>
constexpr std::uint32_t search_entry = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x140850u : 0x13f4e0u;

template<SourcePhysicsContactImage Image>
constexpr std::uint32_t subtract_entry = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x1a6010u : 0x19fd60u;

namespace detail {

// The original arithmetic shifts define the signed walk even when an
// observer changes the remaining count. Capture the host's auxiliary flag.
template<unsigned Count, class Flags>
std::uint32_t shift_signed(Flags& flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto seed = ((flags.bits() & 0xd5u) << 8u) | ((flags.bits() >> 11u) & 1u);
    unsigned char overflow;
    asm volatile("addb $127,%%al;sahf;sarl %3,%1;seto %2;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "+&r"(value), "=&q"(overflow) : "i"(Count) : "cc");
    flags.load((seed & 0xd5u) | (unsigned(overflow) << 11u));
    return value;
#else
    return flags.right(value, Count, 4u, true);
#endif
}

} // namespace detail

// EAX carries count. Stack arguments are key value, DWORD-array base,
// comparator target and context. Returns the index in the original array,
// or UINT32_MAX; the callee consumes its four argument words.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void search(State& state, Route route) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto entry = search_entry<Image>;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t offset) { port.at(entry+offset); };
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };
    const auto push = [&](std::uint32_t offset, unsigned reg) {
        at(offset);
        native_crt_stack::push(state, entry+offset, g[reg]);
    };

    push(0u, ebx);
    at(1u); g[ebx] = read(g[esp]+0xcu);
    push(5u, ebp);
    at(6u); g[ebp] = read(g[esp]+0x18u);
    push(0xau, esi);
    push(0xbu, edi);
    at(0xcu); g[edi] = g[eax];
    at(0xeu); flags.logic(g[edi], 4u);
    at(0x10u);
    if (!flags.zf) {
        do {
            at(0x12u); g[edx] = read(g[esp]+0x14u);
            at(0x16u); g[eax] = g[edi];
            at(0x18u); g[eax] = detail::shift_signed<1>(flags, g[eax]);
            at(0x1au); g[ecx] = read(g[ebx]+g[eax]*4u);
            at(0x1du); g[esi] = g[ebx]+g[eax]*4u;
            push(0x20u, ebp);
            push(0x21u, ecx);
            push(0x22u, edx);
            at(0x23u);
            const auto target = read(g[esp]+0x28u);
            native_crt_stack::push(state, entry+0x23u, entry+0x27u);
            route(state, target, entry+0x23u);
            at(0x27u); flags.logic(g[eax], 4u);
            at(0x29u);
            if (flags.zf) {
                at(0x41u); g[edx] = read(g[esp]+0x18u);
                g[edi] = port.pop(entry+0x45u);
                at(0x46u); g[eax] = g[esi];
                g[esi] = port.pop(entry+0x48u);
                at(0x49u); g[eax] = flags.minus(g[eax], g[edx], 4u);
                g[ebp] = port.pop(entry+0x4bu);
                at(0x4cu); g[eax] = detail::shift_signed<2>(flags, g[eax]);
                g[ebx] = port.pop(entry+0x4fu);
                port.ret(entry+0x50u, 0x10u);
                return;
            }
            at(0x2bu);
            if (!flags.zf && flags.sf == flags.of) {
                at(0x2du); g[ebx] = g[esi]+4u;
                at(0x30u); g[edi] = flags.increment(g[edi], 4u, true);
            }
            at(0x31u); g[edi] = detail::shift_signed<1>(flags, g[edi]);
            at(0x33u); flags.logic(g[edi], 4u);
            at(0x35u);
        } while (!flags.zf);
    }
    g[edi] = port.pop(entry+0x37u);
    g[esi] = port.pop(entry+0x38u);
    g[ebp] = port.pop(entry+0x39u);
    at(0x3au); g[eax] = flags.logic(0xffffffffu, 4u);
    g[ebx] = port.pop(entry+0x3du);
    port.ret(entry+0x3eu, 0x10u);
}

// LevelHandles uses the wrapped subtraction of its first and second value;
// the context word is part of the stdcall frame and is not loaded.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void subtract_values(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto entry = subtract_entry<Image>;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    port.at(entry); g[eax] = physics_step_detail::r(state.memory, g[esp]+4u);
    port.at(entry+4u); g[eax] = port.flags.minus(g[eax], physics_step_detail::r(state.memory, g[esp]+8u), 4u);
    port.ret(entry+8u, 0xcu);
}

} // namespace halo2::native_tu15_dword_binary_search
