#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Float methods produce byte text even in the wide parser. The following
// length and emission stages use the original wide frame's representation.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
std::uint32_t stage_wide_parser_float(State& state, std::uint32_t entry, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    if (entry != pc(0x32de03u) && entry != pc(0x32de0cu))
        throw std::runtime_error("Unverified wide CRT parser floating entry");

    constexpr auto format_method = Address::data(0x46ec80u, 0x469bc0u);
    constexpr auto alternate_method = Address::data(0x46ec8cu, 0x469bccu);
    constexpr auto trim_method = Address::data(0x46ec84u, 0x469bc4u);
    constexpr auto arguments = 0x10u;
    constexpr auto format_flags = 0u - 4u;
    constexpr auto high_flags = format_flags + 1u;
    constexpr auto precision = 0u - 8u;
    constexpr auto text = 0u - 0xcu;
    constexpr auto allocation = 0u - 0x2cu;
    constexpr auto uppercase = 0u - 0x40u;
    constexpr auto value_low = 0u - 0x54u;
    constexpr auto value_high = 0u - 0x50u;
    constexpr auto buffer = 0u - 0x454u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4u) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto local = [&](std::uint32_t offset, unsigned width = 4u) { return read(g[ebp] + offset, width); };
    const auto write = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), g[ebp] + offset, 4, value);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site); write(site, offset, g[reg]);
    };
    const auto set_flags = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t mask, unsigned width) {
        at(site);
        const auto address = g[ebp] + offset;
        auto completed = flags;
        const auto value = completed.logic(read(address, width) | mask, width);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory, commit, pc(site), address, width, value);
        } else {
            physics_step_detail::w(state.memory, {}, pc(site), address, width, value);
            flags = completed;
        }
    };
    const auto push_register = [&](std::uint32_t site, unsigned reg) {
        at(site); native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto push_local = [&](std::uint32_t site, std::uint32_t offset) {
        at(site); native_crt_stack::push(state, pc(site), local(offset));
    };
    const auto call_method = [&](std::uint32_t site, std::uint32_t resume, std::uint32_t slot) {
        at(site);
        const auto target = read(slot);
        native_crt_stack::push(state, pc(site), pc(resume));
        route(state, target, pc(site));
    };

    if (entry == pc(0x32de03u)) {
        at(0x32de03u); write(0x32de03u, uppercase, 1u);
        at(0x32de0au); g[ebx] = flags.plus(g[ebx], g[esi], 4);
    }
    set_flags(0x32de0cu, format_flags, 0x40u, 4);
    at(0x32de10u); flags.minus(local(precision), 0, 4);
    at(0x32de14u); g[edi] = g[ebp] + buffer;
    store(0x32de1au, text, edi);
    at(0x32de1du);
    if (flags.sf != flags.of) {
        at(0x32de23u); write(0x32de23u, precision, 6u);
        at(0x32de2au);
    } else {
        at(0x32df26u);
        if (flags.zf) {
            at(0x32df28u); flags.minus(g[ebx], 'g', 2);
            at(0x32df2cu);
            if (flags.zf) {
                at(0x32df2eu); write(0x32df2eu, precision, 1u);
                at(0x32df35u);
            }
        } else {
            at(0x32df37u); g[eax] = 512u;
            at(0x32df3cu); flags.minus(local(precision), g[eax], 4);
            at(0x32df3fu);
            if (!flags.zf && flags.sf == flags.of) store(0x32df41u, precision, eax);
            at(0x32df44u); g[esi] = 163u;
            at(0x32df49u); flags.minus(local(precision), g[esi], 4);
            at(0x32df4cu);
            if (!flags.zf && flags.sf == flags.of) {
                at(0x32df4eu); g[eax] = local(precision);
                at(0x32df51u); g[eax] = flags.plus(g[eax], 0x15du, 4);
                push_register(0x32df56u, eax);
                at(0x32df57u); native_crt_stack::push(state, pc(0x32df57u), pc(0x32df5cu));
                route(state, pc(0x32cf16u), pc(0x32df57u));
                at(0x32df5cu); flags.logic(g[eax], 4);
                g[ecx] = port.pop(pc(0x32df5eu));
                store(0x32df5fu, allocation, eax);
                at(0x32df62u);
                if (flags.zf) {
                    store(0x32df6bu, precision, esi);
                } else {
                    store(0x32df64u, text, eax);
                    at(0x32df67u); g[edi] = g[eax];
                    at(0x32df69u);
                }
            }
        }
    }

    at(0x32df6eu); g[eax] = local(arguments);
    at(0x32df71u); g[ecx] = read(g[eax]);
    push_local(0x32df73u, uppercase);
    at(0x32df76u); g[eax] = flags.plus(g[eax], 8u, 4);
    push_local(0x32df79u, precision);
    store(0x32df7cu, arguments, eax);
    at(0x32df7fu); g[eax] = read(g[eax] - 4u);
    store(0x32df82u, value_high, eax);
    at(0x32df85u); g[eax] = std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(g[ebx])));
    push_register(0x32df88u, eax);
    at(0x32df89u); g[eax] = g[ebp] + value_low;
    push_register(0x32df8cu, edi);
    push_register(0x32df8du, eax);
    store(0x32df8eu, value_low, ecx);
    call_method(0x32df91u, 0x32df97u, format_method);
    at(0x32df97u); g[esi] = local(format_flags);
    at(0x32df9au); g[esp] = flags.plus(g[esp], 0x14u, 4);
    at(0x32df9du); g[esi] = flags.logic(g[esi] & 0x80u, 4);
    at(0x32dfa3u);
    if (!flags.zf) {
        at(0x32dfa5u); flags.minus(local(precision), 0, 4);
        at(0x32dfa9u);
        if (flags.zf) {
            push_register(0x32dfabu, edi);
            call_method(0x32dfacu, 0x32dfb2u, alternate_method);
            g[ecx] = port.pop(pc(0x32dfb2u));
        }
    }
    at(0x32dfb3u); flags.minus(g[ebx], 'g', 2);
    at(0x32dfb7u);
    if (flags.zf) {
        at(0x32dfb9u); flags.logic(g[esi], 4);
        at(0x32dfbbu);
        if (flags.zf) {
            push_register(0x32dfbdu, edi);
            call_method(0x32dfbeu, 0x32dfc4u, trim_method);
            g[ecx] = port.pop(pc(0x32dfc4u));
        }
    }
    at(0x32dfc5u); flags.minus(read(g[edi], 1), '-', 1);
    at(0x32dfc8u);
    if (flags.zf) {
        set_flags(0x32dfcau, high_flags, 1u, 1);
        at(0x32dfceu); g[edi] = flags.increment(g[edi], 4, false);
        store(0x32dfcfu, text, edi);
    }
    at(0x32dfd2u); g[eax] = g[edi];
    at(0x32dfd4u); g[edx] = g[eax] + 1u;
    do {
        at(0x32dfd7u); state.set(ecx, read(g[eax], 1), 1, 0);
        at(0x32dfd9u); g[eax] = flags.increment(g[eax], 4, false);
        at(0x32dfdau); flags.logic(g[ecx], 1);
        at(0x32dfdcu);
    } while (!flags.zf);
    return pc(0x32dfdeu);
}

} // namespace halo2::native_tu15_crt_stdio
