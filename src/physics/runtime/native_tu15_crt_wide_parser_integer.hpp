#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// The wide parser gathers the argument and radix before entering this stage.
// Its digits are single bytes; the later emission stage widens them.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Divide>
std::uint32_t stage_wide_parser_integer(State& state, std::uint32_t entry, Divide divide) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    if (entry != pc(0x32e0f1u)) throw std::runtime_error("Unverified wide CRT parser integer entry");

    constexpr auto format_flags = 0u - 4u;
    constexpr auto high_flags = format_flags + 1u;
    constexpr auto precision = 0u - 8u;
    constexpr auto digits = 0u - 0xcu;
    constexpr auto radix_or_length = 0u - 0x10u;
    constexpr auto prefix_length = 0u - 0x18u;
    constexpr auto letter_bias = 0u - 0x30u;
    constexpr auto remainder_high = 0u - 0x48u;
    constexpr auto scratch_end = 0u - 0x255u;

    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size = 4u) {
        return physics_step_detail::r(state.memory, address, size);
    };
    const auto local = [&](std::uint32_t offset, unsigned size = 4u) { return read(g[ebp] + offset, size); };
    const auto write = [&](std::uint32_t site, std::uint32_t address, unsigned size, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, size, value);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site);
        write(site, g[ebp] + offset, 4u, g[reg]);
    };
    const auto modify = [&](std::uint32_t site, std::uint32_t offset, unsigned size, auto calculate) {
        at(site);
        const auto address = g[ebp] + offset;
        auto completed = flags;
        const auto value = calculate(completed, read(address, size));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory, commit, pc(site), address, size, value);
        } else {
            write(site, address, size, value);
            flags = completed;
        }
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site);
        native_crt_stack::push(state, pc(site), g[reg]);
    };

    at(0x32e0f1u); flags.logic(g[ebx] & 0x40u, 1);
    at(0x32e0f4u);
    bool negative = false;
    if (!flags.zf) {
        at(0x32e0f6u); flags.logic(g[edx], 4);
        at(0x32e0f8u);
        if (flags.zf || flags.sf != flags.of) {
            at(0x32e0fau); negative = flags.sf != flags.of;
            if (!negative) {
                at(0x32e0fcu); flags.logic(g[eax], 4);
                at(0x32e0feu); negative = flags.cf;
            }
        }
    }
    if (negative) {
        at(0x32e100u); g[eax] = flags.minus(0u, g[eax], 4);
        at(0x32e102u); g[edx] = flags.plus(g[edx], unsigned(flags.cf), 4);
        at(0x32e105u); g[edx] = flags.minus(0u, g[edx], 4);
        modify(0x32e107u, high_flags, 1, [](auto& f, auto value) { return f.logic(value | 1u, 1); });
    }

    at(0x32e10bu); flags.logic(local(format_flags) & g[esi], 4);
    at(0x32e10eu); g[ebx] = g[eax];
    at(0x32e110u); g[edi] = g[edx];
    at(0x32e112u);
    if (flags.zf) {
        at(0x32e114u); g[edi] = flags.logic(0u, 4);
    }
    at(0x32e116u); flags.minus(local(precision), 0u, 4);
    at(0x32e11au);
    if (flags.sf != flags.of) {
        at(0x32e11cu); write(0x32e11cu, g[ebp] + precision, 4, 1u);
        at(0x32e123u);
    } else {
        modify(0x32e125u, format_flags, 4, [](auto& f, auto value) { return f.logic(value & ~8u, 4); });
        at(0x32e129u); g[eax] = 512u;
        at(0x32e12eu); flags.minus(local(precision), g[eax], 4);
        at(0x32e131u);
        if (!flags.zf && flags.sf == flags.of) store(0x32e133u, precision, eax);
    }
    at(0x32e136u); g[eax] = g[ebx];
    at(0x32e138u); g[eax] = flags.logic(g[eax] | g[edi], 4);
    at(0x32e13au);
    if (flags.zf) modify(0x32e13cu, prefix_length, 4, [](auto& f, auto) { return f.logic(0u, 4); });

    at(0x32e140u); g[esi] = g[ebp] + scratch_end;
    for (;;) {
        at(0x32e146u); g[eax] = local(precision);
        modify(0x32e149u, precision, 4, [](auto& f, auto value) { return f.increment(value, 4, true); });
        at(0x32e14cu); flags.logic(g[eax], 4);
        at(0x32e14eu);
        if (flags.zf || flags.sf != flags.of) {
            at(0x32e150u); g[eax] = g[ebx];
            at(0x32e152u); g[eax] = flags.logic(g[eax] | g[edi], 4);
            at(0x32e154u);
            if (flags.zf) break;
        }

        at(0x32e156u); g[eax] = local(radix_or_length);
        at(0x32e159u); g[edx] = 0u - (g[eax] >> 31u);
        push(0x32e15au, edx);
        push(0x32e15bu, eax);
        push(0x32e15cu, edi);
        push(0x32e15du, ebx);
        at(0x32e15eu);
        native_crt_stack::push(state, pc(0x32e15eu), pc(0x32e163u));
        divide(state);
        at(0x32e163u); g[ecx] = flags.plus(g[ecx], '0', 4);
        at(0x32e166u); flags.minus(g[ecx], '9', 4);
        store(0x32e169u, remainder_high, ebx);
        at(0x32e16cu); g[ebx] = g[eax];
        at(0x32e16eu); g[edi] = g[edx];
        at(0x32e170u);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x32e172u); g[ecx] = flags.plus(g[ecx], local(letter_bias), 4);
        }
        at(0x32e175u); write(0x32e175u, g[esi], 1, g[ecx]);
        at(0x32e177u); g[esi] = flags.increment(g[esi], 4, true);
        at(0x32e178u);
    }

    at(0x32e17au); g[eax] = g[ebp] + scratch_end;
    at(0x32e180u); g[eax] = flags.minus(g[eax], g[esi], 4);
    at(0x32e182u); g[esi] = flags.increment(g[esi], 4, false);
    at(0x32e183u); flags.logic(local(high_flags, 1) & 2u, 1);
    store(0x32e187u, radix_or_length, eax);
    store(0x32e18au, digits, esi);
    at(0x32e18du);
    constexpr auto emit = pc(0x32e1a7u);
    if (flags.zf) return emit;

    at(0x32e18fu); g[ecx] = g[esi];
    at(0x32e191u); flags.minus(read(g[ecx], 1), '0', 1);
    at(0x32e194u);
    if (flags.zf) {
        at(0x32e196u); flags.logic(g[eax], 4);
        at(0x32e198u);
        if (!flags.zf) return emit;
    }
    modify(0x32e19au, digits, 4, [](auto& f, auto value) { return f.increment(value, 4, true); });
    at(0x32e19du); g[ecx] = local(digits);
    at(0x32e1a0u); write(0x32e1a0u, g[ecx], 1, '0');
    at(0x32e1a3u); g[eax] = flags.increment(g[eax], 4, false);
    return pc(0x32e1a4u);
}

} // namespace halo2::native_tu15_crt_stdio
