#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_exit_registration {

template<bool Literal, SourcePhysicsContactImage Image, class State, class Register>
void register_exit_status(State &state, Register register_callback) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> frame{state, nullptr, nullptr, {}};
    auto &result = frame.gp[eax];
    auto &flags = frame.flags;

    frame.at(pc(0x32b0b4u));
    const auto callback = physics_step_detail::r(state.memory, frame.gp[esp] + 4u);
    native_crt_stack::push(state, pc(0x32b0b4u), callback);
    frame.at(pc(0x32b0b8u));
    native_crt_stack::push(state, pc(0x32b0b8u), pc(0x32b0bdu));
    register_callback(state);

    frame.at(pc(0x32b0bdu)); result = flags.minus(0, result, 4);
    frame.at(pc(0x32b0bfu)); result = flags.borrow(result, result, 4);
    frame.at(pc(0x32b0c1u)); result = flags.minus(0, result, 4);
    frame.gp[ecx] = frame.pop(pc(0x32b0c3u));
    frame.at(pc(0x32b0c4u)); result = flags.increment(result, 4, true);
    frame.ret(pc(0x32b0c5u), 0);
}

} // namespace halo2::native_crt_exit_registration
