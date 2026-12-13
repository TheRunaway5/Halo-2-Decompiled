#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_reverse_byte_search {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void run(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto direction_flag = 0x400u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto scan = [&](std::uint32_t site) {
        port.at(site);
        while (g[ecx]) {
            const auto byte = read(g[edi], 1);
            flags.minus(low_byte(g[eax]), byte, 1);
            g[edi] += state.other_flags & direction_flag ? 0xffffffffu : 1u;
            --g[ecx];
            if (flags.zf) break;
            // The retained observer protocol publishes count exhaustion,
            // while an equal comparison exits directly to the next site.
            port.at(site);
        }
    };

    port.at(pc(0x32c0a0u)); native_crt_stack::push(state, pc(0x32c0a0u), g[ebp]);
    port.at(pc(0x32c0a1u)); g[ebp] = g[esp];
    port.at(pc(0x32c0a3u)); native_crt_stack::push(state, pc(0x32c0a3u), g[edi]);
    port.at(pc(0x32c0a4u)); g[edi] = read(g[ebp] + 8u);
    port.at(pc(0x32c0a7u)); g[eax] = flags.logic(0u, 4);
    port.at(pc(0x32c0a9u)); g[ecx] = flags.logic(0xffffffffu, 4);
    scan(pc(0x32c0acu));

    port.at(pc(0x32c0aeu)); g[ecx] = flags.plus(g[ecx], 1u, 4);
    port.at(pc(0x32c0b1u)); g[ecx] = flags.minus(0u, g[ecx], 4);
    port.at(pc(0x32c0b3u)); g[edi] = flags.minus(g[edi], 1u, 4);
    port.at(pc(0x32c0b6u)); set_low_byte(g[eax], read(g[ebp] + 0xcu, 1));
    port.at(pc(0x32c0b9u)); state.other_flags |= direction_flag;
    scan(pc(0x32c0bau));

    port.at(pc(0x32c0bcu)); g[edi] = flags.plus(g[edi], 1u, 4);
    port.at(pc(0x32c0bfu));
    const auto actual = read(g[edi], 1);
    flags.minus(actual, low_byte(g[eax]), 1);
    port.at(pc(0x32c0c1u));
    if (flags.zf) {
        port.at(pc(0x32c0c7u)); g[eax] = g[edi];
    } else {
        port.at(pc(0x32c0c3u)); g[eax] = flags.logic(0u, 4);
        port.at(pc(0x32c0c5u));
    }
    port.at(pc(0x32c0c9u)); state.other_flags &= ~direction_flag;
    g[edi] = port.pop(pc(0x32c0cau));
    port.at(pc(0x32c0cbu));
    const auto frame = g[ebp];
    g[ebp] = read(frame);
    g[esp] = frame + 4u;
    port.ret(pc(0x32c0ccu), 0);
}

} // namespace halo2::native_crt_reverse_byte_search
