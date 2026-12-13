#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// A stream without a heap buffer gets its own two-byte inline buffer.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void allocate_stream_buffer(State& state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto requests = Address::data(0x48d540u, 0x488240u);
    constexpr auto increment_requests = pc(0x3305e4u);
    constexpr auto buffer_bytes = 0x1000u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto write = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };

    port.at(increment_requests);
    write(increment_requests, requests, flags.increment(read(requests), 4, false));
    port.push(pc(0x3305eau), buffer_bytes);
    port.call_routed(route, pc(0x3305efu), pc(0x3305f4u), pc(0x32cf16u));
    port.at(pc(0x3305f4u)); flags.logic(g[eax], 4);
    g[ecx] = port.pop(pc(0x3305f6u));
    port.at(pc(0x3305f7u)); g[ecx] = read(g[esp] + 4u);
    port.at(pc(0x3305fbu)); write(pc(0x3305fbu), g[ecx] + 8u, g[eax]);
    port.at(pc(0x3305feu));
    if (!flags.zf) {
        port.at(pc(0x330600u));
        write(pc(0x330600u), g[ecx] + 0xcu, flags.logic(read(g[ecx] + 0xcu) | 8u, 4));
        port.at(pc(0x330604u)); write(pc(0x330604u), g[ecx] + 0x18u, buffer_bytes);
        port.at(pc(0x33060bu));
    } else {
        port.at(pc(0x33060du));
        write(pc(0x33060du), g[ecx] + 0xcu, flags.logic(read(g[ecx] + 0xcu) | 4u, 4));
        port.at(pc(0x330611u)); g[eax] = g[ecx] + 0x14u;
        port.at(pc(0x330614u)); write(pc(0x330614u), g[ecx] + 8u, g[eax]);
        port.at(pc(0x330617u)); write(pc(0x330617u), g[ecx] + 0x18u, 2);
    }
    port.at(pc(0x33061eu)); g[eax] = read(g[ecx] + 8u);
    // Preserve the read and write of the original AND with an immediate zero.
    port.at(pc(0x330621u));
    (void)read(g[ecx] + 4u);
    write(pc(0x330621u), g[ecx] + 4u, flags.logic(0u, 4));
    port.at(pc(0x330625u)); write(pc(0x330625u), g[ecx], g[eax]);
    port.ret(pc(0x330627u), 0);
}

} // namespace halo2::native_tu15_crt_stdio
