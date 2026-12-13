#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_string {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void length_utf16(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;

    port.at(pc(0x32a970u)); g[eax] = physics_step_detail::r(state.memory, g[esp] + 4u);
    do {
        port.at(pc(0x32a974u));
        state.set(ecx, physics_step_detail::r(state.memory, g[eax], 2), 2, 0);
        port.at(pc(0x32a977u)); g[eax] = flags.increment(g[eax], 4, false);
        port.at(pc(0x32a978u)); g[eax] = flags.increment(g[eax], 4, false);
        port.at(pc(0x32a979u)); flags.logic(g[ecx], 2);
        port.at(pc(0x32a97cu));
    } while (!flags.zf);

    // The original reads the caller argument again after scanning.
    port.at(pc(0x32a97eu));
    g[eax] = flags.minus(g[eax], physics_step_detail::r(state.memory, g[esp] + 4u), 4);
    port.at(pc(0x32a982u));
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The following observer sees SAR's physical auxiliary flag.
    auto displacement = g[eax];
    unsigned arithmetic, overflow;
    asm volatile("sarl $1,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "=&a"(arithmetic), "=&d"(overflow), "+&r"(displacement) :: "cc");
    flags.load((arithmetic & 0xd5u) | ((overflow & 1u) << 11u));
    g[eax] = displacement;
#else
    g[eax] = flags.right(g[eax], 1, 4, true);
#endif
    port.at(pc(0x32a984u)); g[eax] = flags.increment(g[eax], 4, true);
    port.ret(pc(0x32a985u), 0);
}

} // namespace halo2::native_tu15_crt_string
