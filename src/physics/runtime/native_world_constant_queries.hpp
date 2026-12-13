#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_world_constant_queries {

template<std::uint32_t Value, class State, class ObserveAddress>
void return_value(State &state, ObserveAddress address) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, false> port{state, nullptr, nullptr, {}};
    port.at(address(0u));
    port.gp[eax] = Value;
    port.ret(address(5u), 0u);
}

} // namespace halo2::native_world_constant_queries
