#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_descriptor {

namespace descriptor_mode_detail {
// These shifts expose their physical flags at the next callback or load.
// Preserve observed x86 OF/AF in addition to architecturally defined flags.
template<bool Right, class Flags>
std::uint32_t index_shift(Flags& flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow{};
    if constexpr (Right) {
        asm volatile("addb $127,%%al;sahf;sarl $5,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "=&d"(overflow), "+&r"(value) :: "cc");
    } else {
        asm volatile("addb $127,%%al;sahf;shll $3,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "=&d"(overflow), "+&r"(value) :: "cc");
    }
    flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    if constexpr (Right) return flags.right(value, 5u, 4, true);
    else return flags.shift(value, 3u, 4);
#endif
}
} // namespace descriptor_mode_detail

// The resize worker temporarily puts its already locked descriptor in
// binary mode, then passes this function's return value to restore it.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void set_descriptor_mode(State& state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto descriptor_table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };

    port.at(pc(0x333da7u)); g[eax] = read(g[esp] + 4u);
    port.at(pc(0x333dabu)); g[ecx] = g[eax];
    port.at(pc(0x333dadu)); g[ecx] = descriptor_mode_detail::index_shift<true>(flags, g[ecx]);
    port.at(pc(0x333db0u)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    port.at(pc(0x333db3u)); g[edx] = descriptor_table + g[ecx] * 4u;
    port.at(pc(0x333dbau)); g[ecx] = g[eax] * 5u;
    port.at(pc(0x333dbdu)); g[eax] = read(g[edx]);
    port.at(pc(0x333dbfu)); g[ecx] = descriptor_mode_detail::index_shift<false>(flags, g[ecx]);
    port.at(pc(0x333dc2u)); g[eax] = read(g[eax] + g[ecx] + 4u, 1);
    port.at(pc(0x333dc7u)); state.push(pc(0x333dc7u), g[esi]);
    port.at(pc(0x333dc8u)); g[esi] = 0x8000u;
    port.at(pc(0x333dcdu)); g[eax] = flags.logic(g[eax] & 0x80u, 4);
    port.at(pc(0x333dd2u)); flags.minus(read(g[esp] + 0xcu), g[esi], 4);
    port.at(pc(0x333dd6u));
    if (flags.zf) {
        port.at(pc(0x333dd8u)); g[edx] = read(g[edx]);
        port.at(pc(0x333ddau)); g[ecx] = g[edx] + g[ecx] + 4u;
        port.at(pc(0x333ddeu));
        const auto previous = read(g[ecx], 1);
        physics_step_detail::w(state.memory, state.observe, pc(0x333ddeu), g[ecx], 1,
                               flags.logic(previous & 0x7fu, 1));
        port.at(pc(0x333de1u));
    } else {
        port.at(pc(0x333de3u)); flags.minus(read(g[esp] + 0xcu), 0x4000u, 4);
        port.at(pc(0x333debu));
        if (!flags.zf) {
            port.call_routed(route, pc(0x333e03u), pc(0x333e08u), pc(0x32f1e5u));
            port.at(pc(0x333e08u));
            physics_step_detail::w(state.memory, state.observe, pc(0x333e08u), g[eax], 4, 0x16u);
            port.at(pc(0x333e0eu)); g[eax] = flags.logic(0xffffffffu, 4);
            g[esi] = port.pop(pc(0x333e11u));
            port.ret(pc(0x333e12u), 0);
            return;
        }
        port.at(pc(0x333dedu)); g[edx] = read(g[edx]);
        port.at(pc(0x333defu)); g[ecx] = g[edx] + g[ecx] + 4u;
        port.at(pc(0x333df3u));
        const auto previous = read(g[ecx], 1);
        physics_step_detail::w(state.memory, state.observe, pc(0x333df3u), g[ecx], 1,
                               flags.logic(previous | 0x80u, 1));
    }

    // Preserve the original arithmetic flags and ESI read at ADD. The
    // result is the old descriptor mode (0x4000 text or 0x8000 binary).
    port.at(pc(0x333df6u)); g[eax] = flags.minus(0, g[eax], 4);
    port.at(pc(0x333df8u)); g[eax] = flags.borrow(g[eax], g[eax], 4);
    port.at(pc(0x333dfau)); g[eax] = flags.logic(g[eax] & 0xffffc000u, 4);
    port.at(pc(0x333dffu)); g[eax] = flags.plus(g[eax], g[esi], 4);
    g[esi] = port.pop(pc(0x333e01u));
    port.ret(pc(0x333e02u), 0);
}

} // namespace halo2::native_tu15_crt_descriptor
