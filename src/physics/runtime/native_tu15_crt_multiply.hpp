#pragma once

#include "physics/runtime/native_tu15_crt_divide.hpp"

namespace halo2::native_tu15_crt_integer {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void multiply_low_64(State &state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    const auto word = [&](std::uint32_t offset) {
        return physics_step_detail::r(state.memory, g[esp] + offset);
    };

    port.at(pc(0x32acd0u)); g[eax] = word(8);
    port.at(pc(0x32acd4u)); g[ecx] = word(16);
    port.at(pc(0x32acd8u)); g[ecx] = port.flags.logic(g[ecx] | g[eax], 4);
    port.at(pc(0x32acdau)); g[ecx] = word(12);
    port.at(pc(0x32acdeu));
    if (port.flags.zf) {
        port.at(pc(0x32ace0u)); g[eax] = word(4);
        port.at(pc(0x32ace4u)); detail::unsigned_operation<false>(state, g[ecx]);
        port.ret(pc(0x32ace6u), 16);
        return;
    }

    // The two mixed products contribute only their low words to the high
    // word of the result. Retain the original order of frame reads.
    port.at(pc(0x32ace9u)); native_crt_stack::push(state, pc(0x32ace9u), g[ebx]);
    port.at(pc(0x32aceau)); detail::unsigned_operation<false>(state, g[ecx]);
    port.at(pc(0x32acecu)); g[ebx] = g[eax];
    port.at(pc(0x32aceeu)); g[eax] = word(8);
    port.at(pc(0x32acf2u)); detail::unsigned_operation<false>(state, word(20));
    port.at(pc(0x32acf6u)); g[ebx] = port.flags.plus(g[ebx], g[eax], 4);
    port.at(pc(0x32acf8u)); g[eax] = word(8);
    port.at(pc(0x32acfcu)); detail::unsigned_operation<false>(state, g[ecx]);
    port.at(pc(0x32acfeu)); g[edx] = port.flags.plus(g[edx], g[ebx], 4);
    g[ebx] = port.pop(pc(0x32ad00u));
    port.ret(pc(0x32ad01u), 16);
}

} // namespace halo2::native_tu15_crt_integer
