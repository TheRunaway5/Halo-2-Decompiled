#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "rendering/renderer/native_tu15_crc32_update_systems.hpp"

namespace halo2::native_arena_crc32_update {

namespace detail {
// The callback between SHR and INC observes the host's complete arithmetic
// flags. OF and AF are undefined by the ISA for this shift count.
template<class Flags>
std::uint32_t discard_low_byte(Flags& flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned char overflow;
    asm volatile("addb $127,%%al;sahf;shrl $8,%1;seto %2;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "+&r"(value), "=&q"(overflow) :: "cc");
    flags.load((seed & 0xd5u) | (unsigned(overflow) << 11u));
    return value;
#else
    return flags.right(value, 8, 4, false);
#endif
}
} // namespace detail

// Folded owners publish canonical MapPack PCs. TU1.5 owners use the original
// TU1.5 PCs while preserving the same image-selected cache operands.
template<bool Literal, std::uint32_t ObservationOffset = 0u, class State, class Initialize>
void run(State& state, Initialize initialize) {
    using namespace native_object_tick_detail::boundary;
    const bool tu15 = state.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto ready = tu15 ? native_crc32_update::crc_table_init_flag_global : 0x566305u;
    const auto table = tu15 ? native_crc32_update::crc_table_global : 0x566338u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& gp = port.gp;
    auto& flags = port.flags;
    const auto pc = [](std::uint32_t canonical) { return canonical + ObservationOffset; };
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto write = [&](std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, value);
    };

    at(0x1656a0u);
    native_crt_stack::push(state, pc(0x1656a0u), gp[ebp]);
    at(0x1656a1u);
    gp[ebp] = read(gp[esp] + 8u);
    at(0x1656a5u);
    native_crt_stack::push(state, pc(0x1656a5u), gp[esi]);
    at(0x1656a6u);
    gp[esi] = gp[eax];
    at(0x1656a8u);
    set_low_byte(gp[eax], read(ready, 1));
    at(0x1656adu);
    flags.logic(std::uint8_t(gp[eax]), 1);
    at(0x1656afu);
    if (flags.zf) {
        at(0x1656b1u);
        gp[edx] = table;
        at(0x1656b6u);
        native_crt_stack::push(state, pc(0x1656b6u), tu15 ? 0x166a9bu : 0x1656bbu);
        initialize(state);
        at(0x1656bbu);
        write(0x1656bbu, ready, 1, 1);
    }

    at(0x1656c2u);
    flags.logic(gp[edi], 4);
    at(0x1656c4u);
    gp[eax] = read(gp[ebp]);
    at(0x1656c7u);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x1656c9u);
        gp[edx] = gp[edi];
        at(0x1656cbu);
        do {
            at(0x1656d0u);
            gp[ecx] = flags.logic(0u, 4);
            at(0x1656d2u);
            set_low_byte(gp[ecx], read(gp[esi], 1));
            at(0x1656d4u);
            gp[ecx] = flags.logic(gp[ecx] ^ gp[eax], 4);
            at(0x1656d6u);
            gp[ecx] = flags.logic(gp[ecx] & 0xffu, 4);
            at(0x1656dcu);
            gp[ecx] = read(table + gp[ecx] * 4u);
            at(0x1656e3u);
            gp[eax] = detail::discard_low_byte(flags, gp[eax]);
            at(0x1656e6u);
            gp[esi] = flags.increment(gp[esi], 4, false);
            at(0x1656e7u);
            gp[eax] = flags.logic(gp[eax] ^ gp[ecx], 4);
            at(0x1656e9u);
            gp[edx] = flags.increment(gp[edx], 4, true);
            at(0x1656eau);
        } while (!flags.zf);
    }

    gp[esi] = port.pop(pc(0x1656ecu));
    at(0x1656edu);
    write(0x1656edu, gp[ebp], 4, gp[eax]);
    gp[ebp] = port.pop(pc(0x1656f0u));
    port.ret(pc(0x1656f1u), native_crc32_update::stack_cleanup_bytes);
}

// The two external TU1.5 callers use the regular World required-owner ABI;
// that dispatcher owns the child and its observation namespace.
template<bool Literal, class State>
void run_required_tu15(State& state) {
    run<Literal, 0x13e0u>(state, [](State& child) {
        child.required(0x166a96u, 0x166ae0u, false);
    });
}

} // namespace halo2::native_arena_crc32_update
