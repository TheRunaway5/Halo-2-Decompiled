#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_single_byte_widen {

// Single-byte CRT conversion. A null source or zero limit returns zero
// without accessing either buffer. A source terminator clears the optional
// destination and returns zero. All other bytes widen without sign extension.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void convert(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto zero_result = [&] {
        port.at(pc(0x3303aau)); g[eax] = flags.logic(0u, 4);
        port.ret(pc(0x3303acu), 0);
    };

    port.at(pc(0x330389u)); g[eax] = read(g[esp] + 8u);
    port.at(pc(0x33038du)); flags.logic(g[eax], 4);
    port.at(pc(0x33038fu));
    if (flags.zf) {
        zero_result();
        return;
    }
    port.at(pc(0x330391u)); flags.minus(read(g[esp] + 0xcu), 0u, 4);
    port.at(pc(0x330396u));
    if (flags.zf) {
        zero_result();
        return;
    }
    port.at(pc(0x330398u)); state.set(eax, read(g[eax], 1), 1, 0);
    port.at(pc(0x33039au)); flags.logic(g[eax] & 0xffu, 1);
    port.at(pc(0x33039cu));
    if (flags.zf) {
        port.at(pc(0x33039eu)); g[eax] = read(g[esp] + 4u);
        port.at(pc(0x3303a2u)); flags.logic(g[eax], 4);
        port.at(pc(0x3303a4u));
        if (!flags.zf) {
            // The original AND memory operand reads before writing. Its
            // arithmetic flags retire only after a successful write.
            port.at(pc(0x3303a6u));
            const auto destination = g[eax];
            const auto previous = read(destination, 2);
            auto completed = flags;
            const auto zero_word = completed.logic(0u, 2);
            physics_step_detail::w(state.memory, {}, pc(0x3303a6u), destination, 2, zero_word);
            flags = completed;
            if (state.observe) {
                state.observe({pc(0x3303a6u), destination,
                    {std::byte(previous & 0xffu), std::byte(previous >> 8)},
                    {std::byte{0}, std::byte{0}}});
            }
        }
        zero_result();
        return;
    }

    port.at(pc(0x3303adu)); g[ecx] = read(g[esp] + 4u);
    port.at(pc(0x3303b1u)); flags.logic(g[ecx], 4);
    port.at(pc(0x3303b3u));
    if (!flags.zf) {
        port.at(pc(0x3303b5u)); state.set(eax, g[eax] & 0xffu, 2, 0);
        port.at(pc(0x3303b9u));
        physics_step_detail::w(state.memory, state.observe, pc(0x3303b9u), g[ecx], 2, g[eax] & 0xffffu);
    }
    port.at(pc(0x3303bcu)); g[eax] = flags.logic(0u, 4);
    port.at(pc(0x3303beu)); g[eax] = flags.increment(g[eax], 4, false);
    port.ret(pc(0x3303bfu), 0);
}

} // namespace halo2::native_crt_single_byte_widen
