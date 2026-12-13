#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_exit {

// Cold formatter method slots point here until the floating-point
// registration routine publishes the working methods.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Fatal>
void missing_float_support(State& state, Fatal fatal) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    port.push(pc(0x3334e7u), 2u);
    port.call(pc(0x3334e9u), pc(0x3334eeu), pc(0x32ed75u), fatal);
    port.gp[ecx] = port.pop(pc(0x3334eeu));
    port.ret(pc(0x3334efu), 0);
}

} // namespace halo2::native_tu15_crt_exit
