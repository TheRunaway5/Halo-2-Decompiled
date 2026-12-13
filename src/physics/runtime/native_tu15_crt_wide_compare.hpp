#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_string {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void compare_bounded_utf16(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& registers = port.gp;
    auto& flags = port.flags;
    const auto word = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto code_unit = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address, 2);
    };

    port.at(pc(0x32bde4u)); native_crt_stack::push(state, pc(0x32bde4u), registers[ebp]);
    port.at(pc(0x32bde5u)); registers[ebp] = registers[esp];
    port.at(pc(0x32bde7u)); flags.minus(word(registers[ebp] + 16u), 0, 4);
    port.at(pc(0x32bdebu));
    if (flags.zf) {
        port.at(pc(0x32bdedu)); registers[eax] = flags.logic(0, 4);
        registers[ebp] = port.pop(pc(0x32bdefu));
        port.ret(pc(0x32bdf0u), 0);
        return;
    }

    port.at(pc(0x32bdf1u)); registers[ecx] = word(registers[ebp] + 8u);
    port.at(pc(0x32bdf4u)); registers[edx] = word(registers[ebp] + 12u);
    for (;;) {
        // The original decrements the actual argument slot, including on the
        // last comparison. Publish each decrement before testing its result.
        port.at(pc(0x32bdf7u));
        const auto count_address = registers[ebp] + 16u;
        const auto remaining = flags.increment(word(count_address), 4, true);
        physics_step_detail::w(state.memory, state.observe, pc(0x32bdf7u), count_address, 4, remaining);
        port.at(pc(0x32bdfau));
        if (flags.zf) break;
        port.at(pc(0x32bdfcu)); state.set(eax, code_unit(registers[ecx]), 2, 0);
        port.at(pc(0x32bdffu)); flags.logic(registers[eax] & 0xffffu, 2);
        port.at(pc(0x32be02u));
        if (flags.zf) break;
        port.at(pc(0x32be04u)); flags.minus(registers[eax] & 0xffffu, code_unit(registers[edx]), 2);
        port.at(pc(0x32be07u));
        if (!flags.zf) break;
        port.at(pc(0x32be09u)); registers[ecx] = flags.increment(registers[ecx], 4, false);
        port.at(pc(0x32be0au)); registers[ecx] = flags.increment(registers[ecx], 4, false);
        port.at(pc(0x32be0bu)); registers[edx] = flags.increment(registers[edx], 4, false);
        port.at(pc(0x32be0cu)); registers[edx] = flags.increment(registers[edx], 4, false);
        port.at(pc(0x32be0du));
    }

    // Both code units are loaded again on the terminating iteration.
    port.at(pc(0x32be0fu)); registers[eax] = code_unit(registers[ecx]);
    port.at(pc(0x32be12u)); registers[ecx] = code_unit(registers[edx]);
    port.at(pc(0x32be15u)); registers[eax] = flags.minus(registers[eax], registers[ecx], 4);
    registers[ebp] = port.pop(pc(0x32be17u));
    port.ret(pc(0x32be18u), 0);
}

} // namespace halo2::native_tu15_crt_string
