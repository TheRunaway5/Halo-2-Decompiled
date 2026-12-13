#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_time_frame {

template<SourcePhysicsContactImage Image>
struct ClockImport {
    static constexpr auto address = native_crt_image::Addresses<Image>::data;
    static constexpr auto instruction = address(0x33a4d3u, 0x336983u);
    static constexpr auto cell = address(0x41b668u, 0x417bc8u);
};

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void tail(State& state, Route route) {
    using namespace native_object_tick_detail::boundary;
    using Import = ClockImport<Image>;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    port.at(Import::instruction);
    route(state, physics_step_detail::r(state.memory, Import::cell), Import::instruction, true);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Clock, class Quotient>
void run(State& state, Clock clock, Quotient quotient) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto epoch_offset_low = 0x2ac18000u;
    constexpr auto epoch_offset_high = 0xfe624e21u;
    constexpr auto ticks_per_second = 10000000u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };

    port.at(pc(0x32bbaeu));
    state.push(pc(0x32bbaeu), g[ebp]);
    port.at(pc(0x32bbafu));
    g[ebp] = g[esp];
    port.at(pc(0x32bbb1u));
    state.push(pc(0x32bbb1u), g[ecx]);
    port.at(pc(0x32bbb2u));
    state.push(pc(0x32bbb2u), g[ecx]);
    port.at(pc(0x32bbb3u));
    g[eax] = g[ebp] - 8u;
    port.at(pc(0x32bbb6u));
    state.push(pc(0x32bbb6u), g[eax]);
    port.call(pc(0x32bbb7u), pc(0x32bbbcu), ClockImport<Image>::instruction, clock);
    port.at(pc(0x32bbbcu));
    g[eax] = read(g[ebp] - 8u);
    port.at(pc(0x32bbbfu));
    g[ecx] = read(g[ebp] - 4u);

    port.push(pc(0x32bbc2u), 0u);
    port.at(pc(0x32bbc4u));
    g[eax] = flags.plus(g[eax], epoch_offset_low, 4u);
    port.push(pc(0x32bbc9u), ticks_per_second);
    port.at(pc(0x32bbceu));
    const auto previous_high = g[ecx];
    const auto adjusted_high = std::uint64_t(previous_high) + epoch_offset_high + unsigned(flags.cf);
    g[ecx] = std::uint32_t(adjusted_high);
    flags.cf = (adjusted_high >> 32u) != 0;
    const auto high_change = previous_high ^ g[ecx];
    flags.of = ((~(previous_high ^ epoch_offset_high) & high_change) >> 31u) != 0;
    flags.af = ((high_change ^ epoch_offset_high) & 0x10u) != 0;
    flags.result(g[ecx], 4u);
    port.at(pc(0x32bbd4u));
    state.push(pc(0x32bbd4u), g[ecx]);
    port.at(pc(0x32bbd5u));
    state.push(pc(0x32bbd5u), g[eax]);
    port.call(pc(0x32bbd6u), pc(0x32bbdbu), pc(0x32ae00u), quotient);

    port.at(pc(0x32bbdbu));
    g[ecx] = read(g[ebp] + 8u);
    port.at(pc(0x32bbdeu));
    flags.logic(g[ecx], 4u);
    port.at(pc(0x32bbe0u));
    if (!flags.zf) {
        port.at(pc(0x32bbe2u));
        physics_step_detail::w(state.memory, state.observe, pc(0x32bbe2u), g[ecx], 4u, g[eax]);
    }
    port.at(pc(0x32bbe4u));
    g[esp] = g[ebp];
    g[ebp] = state.pop();
    port.ret(pc(0x32bbe5u), 0u);
}

} // namespace halo2::native_crt_time_frame
