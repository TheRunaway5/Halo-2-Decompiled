#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

namespace parser_count_detail {

// The count conversion writes through the current variable argument and
// enters the parser's shared cleanup without emitting a character.
template<bool Literal, SourcePhysicsContactImage Image, bool Wide, class State>
std::uint32_t write_count(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto crt = native_crt_image::Addresses<Image>::crt;
    constexpr std::uint32_t site_offset = Wide ? 0x32e09fu - 0x32d7a6u : 0u;
    constexpr auto pc = [](std::uint32_t narrow_site) { return crt(narrow_site + site_offset); };
    constexpr std::uint32_t argument_cursor = 0x10u;
    constexpr std::uint32_t flags_byte = 0u - 4u;
    constexpr std::uint32_t count = 0u - 0x14u;
    constexpr std::uint32_t suppress = 0u - (Wide ? 0x34u : 0x30u);
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size = 4u) {
        return physics_step_detail::r(state.memory,address,size);
    };
    const auto write = [&](std::uint32_t site, std::uint32_t address, unsigned size, std::uint32_t value) {
        physics_step_detail::w(state.memory,state.observe,pc(site),address,size,value);
    };

    at(0x32d7a6u);
    const auto cursor_address = g[ebp] + argument_cursor;
    auto advanced_flags = flags;
    const auto next_argument = advanced_flags.plus(read(cursor_address),4u,4);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
            flags = advanced_flags;
            state.observe(record);
        };
        physics_step_detail::w(state.memory,commit,pc(0x32d7a6u),cursor_address,4,next_argument);
    } else {
        write(0x32d7a6u,cursor_address,4,next_argument);
        flags = advanced_flags;
    }
    at(0x32d7aau); flags.logic(read(g[ebp] + flags_byte,1) & 0x20u,1);
    at(0x32d7aeu); g[eax] = read(g[ebp] + argument_cursor);
    at(0x32d7b1u); g[eax] = read(g[eax] - 4u);
    at(0x32d7b4u);
    if (flags.zf) {
        at(0x32d7bfu); g[ecx] = read(g[ebp] + count);
        at(0x32d7c2u); write(0x32d7c2u,g[eax],4,g[ecx]);
    } else {
        at(0x32d7b6u); state.set(ecx,read(g[ebp] + count,2),2,0);
        at(0x32d7bau); write(0x32d7bau,g[eax],2,g[ecx]);
        at(0x32d7bdu);
    }
    at(0x32d7c4u); write(0x32d7c4u,g[ebp] + suppress,4,1u);
    at(0x32d7cbu);
    return crt(Wide ? 0x32e29fu : 0x32d997u);
}

} // namespace parser_count_detail

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::uint32_t write_parser_count(State& state) {
    return parser_count_detail::write_count<Literal, Image, false>(state);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::uint32_t write_wide_parser_count(State& state) {
    return parser_count_detail::write_count<Literal, Image, true>(state);
}

} // namespace halo2::native_tu15_crt_stdio
