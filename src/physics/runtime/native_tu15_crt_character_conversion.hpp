#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_character_conversion {

// The formatter's character conversion accepts one code unit up to 0xff.
// No locale table or host encoding participates in this image's routine.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void to_byte(State& state, Route route) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;

    port.at(pc(0x3305b9u)); g[ecx] = physics_step_detail::r(state.memory, g[esp] + 4u, 4);
    port.at(pc(0x3305bdu)); flags.logic(g[ecx], 4);
    port.at(pc(0x3305bfu));
    if (flags.zf) {
        port.at(pc(0x3305c1u)); g[eax] = flags.logic(0u, 4);
        port.ret(pc(0x3305c3u), 0);
        return;
    }

    port.at(pc(0x3305c4u));
    const auto code_unit = physics_step_detail::r(state.memory, g[esp] + 8u, 2);
    state.set(eax, code_unit, 2, 0);
    port.at(pc(0x3305c9u)); flags.minus(state.reg(eax, 2, 0), 0xffu, 2);
    port.at(pc(0x3305cdu));
    if (!flags.cf && !flags.zf) {
        port.call_routed(route, pc(0x3305cfu), pc(0x3305d4u), pc(0x32f1e5u));
        port.at(pc(0x3305d4u));
        physics_step_detail::w(state.memory, state.observe, pc(0x3305d4u), g[eax], 4, 0x2au);
        port.at(pc(0x3305dau)); g[eax] = flags.logic(0xffffffffu, 4);
        port.ret(pc(0x3305ddu), 0);
        return;
    }

    port.at(pc(0x3305deu));
    physics_step_detail::w(state.memory, state.observe, pc(0x3305deu), g[ecx], 1, low_byte(g[eax]));
    port.at(pc(0x3305e0u)); g[eax] = flags.logic(0u, 4);
    port.at(pc(0x3305e2u)); g[eax] = flags.increment(g[eax], 4, false);
    port.ret(pc(0x3305e3u), 0);
}

} // namespace halo2::native_tu15_crt_character_conversion
