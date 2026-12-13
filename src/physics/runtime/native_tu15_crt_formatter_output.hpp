#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Flush>
void emit_character(State& state, Flush flush) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto change = [&](std::uint32_t site, std::uint32_t address, bool decrement) {
        const auto before = physics_step_detail::r(state.memory, address);
        const auto after = flags.increment(before, 4, decrement);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, after);
    };

    port.at(pc(0x32d1cau));
    flags.logic(physics_step_detail::r(state.memory, g[ecx] + 0xcu, 1) & 0x40u, 1);
    port.at(pc(0x32d1ceu));
    bool count_only = false;
    if (!flags.zf) {
        port.at(pc(0x32d1d0u));
        flags.minus(physics_step_detail::r(state.memory, g[ecx] + 8u), 0u, 4);
        port.at(pc(0x32d1d4u));
        count_only = flags.zf;
    }
    if (!count_only) {
        port.at(pc(0x32d1d6u));
        change(pc(0x32d1d6u), g[ecx] + 4u, true);
        port.at(pc(0x32d1d9u));
        if (flags.sf) {
            port.at(pc(0x32d1e6u));
            const auto byte = std::uint8_t(low_byte(g[eax]));
            g[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(byte)));
            port.at(pc(0x32d1e9u)); state.push(pc(0x32d1e9u), g[ecx]);
            port.at(pc(0x32d1eau)); state.push(pc(0x32d1eau), g[eax]);
            port.call(pc(0x32d1ebu), pc(0x32d1f0u), pc(0x32d0b1u), flush);
            g[ecx] = port.pop(pc(0x32d1f0u));
            g[ecx] = port.pop(pc(0x32d1f1u));
        } else {
            port.at(pc(0x32d1dbu)); g[edx] = physics_step_detail::r(state.memory, g[ecx]);
            port.at(pc(0x32d1ddu));
            physics_step_detail::w(state.memory, state.observe, pc(0x32d1ddu), g[edx], 1, low_byte(g[eax]));
            port.at(pc(0x32d1dfu));
            change(pc(0x32d1dfu), g[ecx], false);
            port.at(pc(0x32d1e1u)); g[eax] = low_byte(g[eax]);
            port.at(pc(0x32d1e4u));
        }
        port.at(pc(0x32d1f2u)); flags.minus(g[eax], 0xffffffffu, 4);
        port.at(pc(0x32d1f5u));
        if (flags.zf) {
            port.at(pc(0x32d1f7u));
            const auto before = physics_step_detail::r(state.memory, g[esi]);
            physics_step_detail::w(state.memory, state.observe, pc(0x32d1f7u), g[esi], 4,
                                   flags.logic(before | g[eax], 4));
            port.ret(pc(0x32d1f9u), 0);
            return;
        }
    }
    port.at(pc(0x32d1fau)); change(pc(0x32d1fau), g[esi], false);
    port.ret(pc(0x32d1fcu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit>
void emit_repeat(State& state, Emit emit) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    port.at(pc(0x32d1fdu)); state.push(pc(0x32d1fdu), g[ebp]);
    port.at(pc(0x32d1feu)); g[ebp] = g[esp];
    port.at(pc(0x32d200u)); state.push(pc(0x32d200u), g[esi]);
    port.at(pc(0x32d201u)); g[esi] = g[eax];
    port.at(pc(0x32d203u));
    for (;;) {
        port.at(pc(0x32d218u));
        flags.minus(physics_step_detail::r(state.memory, g[ebp] + 0xcu), 0u, 4);
        port.at(pc(0x32d21cu));
        if (flags.zf || flags.sf != flags.of) break;
        port.at(pc(0x32d205u)); g[ecx] = physics_step_detail::r(state.memory, g[ebp] + 0x10u);
        port.at(pc(0x32d208u)); state.set(eax, physics_step_detail::r(state.memory, g[ebp] + 8u, 1), 1, 0);
        port.at(pc(0x32d20bu));
        const auto remaining = physics_step_detail::r(state.memory, g[ebp] + 0xcu);
        physics_step_detail::w(state.memory, state.observe, pc(0x32d20bu), g[ebp] + 0xcu, 4,
                               flags.increment(remaining, 4, true));
        port.call(pc(0x32d20eu), pc(0x32d213u), pc(0x32d1cau), emit);
        port.at(pc(0x32d213u));
        flags.minus(physics_step_detail::r(state.memory, g[esi]), 0xffffffffu, 4);
        port.at(pc(0x32d216u));
        if (flags.zf) break;
    }
    g[esi] = port.pop(pc(0x32d21eu));
    g[ebp] = port.pop(pc(0x32d21fu));
    port.ret(pc(0x32d220u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit>
void emit_span(State& state, Emit emit) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    port.at(pc(0x32d221u));
    flags.logic(physics_step_detail::r(state.memory, g[edi] + 0xcu, 1) & 0x40u, 1);
    port.at(pc(0x32d225u)); state.push(pc(0x32d225u), g[ebx]);
    port.at(pc(0x32d226u)); state.push(pc(0x32d226u), g[esi]);
    port.at(pc(0x32d227u)); g[esi] = g[eax];
    port.at(pc(0x32d229u)); g[ebx] = g[ecx];
    port.at(pc(0x32d22bu));
    bool count_only = false;
    if (!flags.zf) {
        port.at(pc(0x32d22du));
        flags.minus(physics_step_detail::r(state.memory, g[edi] + 8u), 0u, 4);
        port.at(pc(0x32d231u));
        count_only = flags.zf;
    }
    if (count_only) {
        port.at(pc(0x32d233u)); g[eax] = physics_step_detail::r(state.memory, g[esp] + 0xcu);
        port.at(pc(0x32d237u));
        const auto count = physics_step_detail::r(state.memory, g[esi]);
        physics_step_detail::w(state.memory, state.observe, pc(0x32d237u), g[esi], 4,
                               flags.plus(count, g[eax], 4));
        port.at(pc(0x32d239u));
    } else {
        for (;;) {
            port.at(pc(0x32d24eu));
            flags.minus(physics_step_detail::r(state.memory, g[esp] + 0xcu), 0u, 4);
            port.at(pc(0x32d253u));
            if (flags.zf || flags.sf != flags.of) break;
            port.at(pc(0x32d23bu)); state.set(eax, physics_step_detail::r(state.memory, g[ebx], 1), 1, 0);
            port.at(pc(0x32d23du));
            const auto remaining = physics_step_detail::r(state.memory, g[esp] + 0xcu);
            physics_step_detail::w(state.memory, state.observe, pc(0x32d23du), g[esp] + 0xcu, 4,
                                   flags.increment(remaining, 4, true));
            port.at(pc(0x32d241u)); g[ecx] = g[edi];
            port.call(pc(0x32d243u), pc(0x32d248u), pc(0x32d1cau), emit);
            port.at(pc(0x32d248u)); g[ebx] = flags.increment(g[ebx], 4, false);
            port.at(pc(0x32d249u));
            flags.minus(physics_step_detail::r(state.memory, g[esi]), 0xffffffffu, 4);
            port.at(pc(0x32d24cu));
            if (flags.zf) break;
        }
    }
    g[esi] = port.pop(pc(0x32d255u));
    g[ebx] = port.pop(pc(0x32d256u));
    port.ret(pc(0x32d257u), 0);
}

} // namespace halo2::native_tu15_crt_stdio
