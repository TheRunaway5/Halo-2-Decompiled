#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_utf16_find {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void run(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width) {
        return physics_step_detail::r(state.memory, address, width);
    };

    port.at(pc(0x32bdc2u));
    g[eax] = read(g[esp] + 4u, 4u);
    port.at(pc(0x32bdc6u));
    state.set(edx, read(g[esp] + 8u, 2u), 2u, 0u);
    port.at(pc(0x32bdcbu));

    for (;;) {
        port.at(pc(0x32bdd4u));
        state.set(ecx, read(g[eax], 2u), 2u, 0u);
        port.at(pc(0x32bdd7u));
        flags.logic(std::uint16_t(g[ecx]), 2u);
        port.at(pc(0x32bddau));
        if (flags.zf) {
            port.at(pc(0x32bddcu));
            flags.minus(std::uint16_t(g[ecx]), std::uint16_t(g[edx]), 2u);
            port.at(pc(0x32bddfu));
            if (!flags.zf) {
                port.at(pc(0x32bde1u));
                g[eax] = flags.logic(0u, 4u);
            }
            break;
        }

        port.at(pc(0x32bdcdu));
        flags.minus(std::uint16_t(g[ecx]), std::uint16_t(g[edx]), 2u);
        port.at(pc(0x32bdd0u));
        if (flags.zf) break;
        port.at(pc(0x32bdd2u));
        g[eax] = flags.increment(g[eax], 4u, false);
        port.at(pc(0x32bdd3u));
        g[eax] = flags.increment(g[eax], 4u, false);
    }

    port.ret(pc(0x32bde3u), 0u);
}

} // namespace halo2::native_crt_utf16_find
