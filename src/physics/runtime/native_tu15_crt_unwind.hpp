#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_exit::unwind {
using namespace native_object_tick_detail::boundary;

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void unwind_handler(State &state) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[ecx] = p.read(pc(0x32ad24u), g[esp] + 4u, 4);
    p.flags.logic(p.read(pc(0x32ad28u), g[ecx] + 4u, 4) & 6u, 4);
    p.at(pc(0x32ad2fu)); g[eax] = 1u;
    p.at(pc(0x32ad34u));
    if (!p.flags.zf) {
        g[eax] = p.read(pc(0x32ad36u), g[esp] + 8u, 4);
        g[edx] = p.read(pc(0x32ad3au), g[esp] + 0x10u, 4);
        p.store(pc(0x32ad3eu), g[edx], 4, g[eax]);
        p.at(pc(0x32ad40u)); g[eax] = 3u;
    }
    p.ret(pc(0x32ad45u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void record_finalizer(State &state) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x32addau), g[ebx]);
    p.push(pc(0x32addbu), g[ecx]);
    p.at(pc(0x32addcu)); g[ebx] = native_crt_image::Addresses<Image>::data(0x46e4e0u, 0x469420u);
    g[ecx] = p.read(pc(0x32ade1u), g[ebp] + 8u, 4);
    p.store(pc(0x32ade4u), g[ebx] + 8u, 4, g[ecx]);
    p.store(pc(0x32ade7u), g[ebx] + 4u, 4, g[eax]);
    p.store(pc(0x32adeau), g[ebx] + 0xcu, 4, g[ebp]);
    g[ecx] = p.pop(pc(0x32adedu));
    g[ebx] = p.pop(pc(0x32adeeu));
    p.ret(pc(0x32adefu), 4);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void unwind_local_frame(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x32ad46u), g[ebx]);
    p.push(pc(0x32ad47u), g[esi]);
    p.push(pc(0x32ad48u), g[edi]);
    g[eax] = p.read(pc(0x32ad49u), g[esp] + 0x10u, 4);
    p.push(pc(0x32ad4du), g[eax]);
    p.push(pc(0x32ad4eu), 0xfffffffeu);
    p.push(pc(0x32ad50u), pc(0x32ad24u));
    const auto previous_frame = p.read(pc(0x32ad55u), state.fs_base, 4);
    state.push(pc(0x32ad55u), previous_frame);
    p.store(pc(0x32ad5cu), state.fs_base, 4, g[esp]);
    for (;;) {
        g[eax] = p.read(pc(0x32ad63u), g[esp] + 0x20u, 4);
        g[ebx] = p.read(pc(0x32ad67u), g[eax] + 8u, 4);
        g[esi] = p.read(pc(0x32ad6au), g[eax] + 0xcu, 4);
        p.at(pc(0x32ad6du)); flags.minus(g[esi], 0xffffffffu, 4);
        p.at(pc(0x32ad70u));
        if (flags.zf) break;
        flags.minus(g[esi], p.read(pc(0x32ad72u), g[esp] + 0x24u, 4), 4);
        p.at(pc(0x32ad76u));
        if (flags.zf) break;
        p.at(pc(0x32ad78u)); g[esi] += g[esi] * 2u;
        const auto scope = [&] { return g[ebx] + g[esi] * 4u; };
        g[ecx] = p.read(pc(0x32ad7bu), scope(), 4);
        p.store(pc(0x32ad7eu), g[esp] + 8u, 4, g[ecx]);
        p.store(pc(0x32ad82u), g[eax] + 0xcu, 4, g[ecx]);
        flags.minus(p.read(pc(0x32ad85u), scope() + 4u, 4), 0u, 4);
        p.at(pc(0x32ad8au));
        if (flags.zf) {
            p.push(pc(0x32ad8cu), 0x101u);
            g[eax] = p.read(pc(0x32ad91u), scope() + 8u, 4);
            p.call(pc(0x32ad95u), pc(0x32ad9au), pc(0x32addau), record_finalizer<Literal, Image, State>);
            const auto finalizer = p.read(pc(0x32ad9au), scope() + 8u, 4);
            state.push(pc(0x32ad9au), pc(0x32ad9eu));
            route(state, finalizer, pc(0x32ad9au));
        }
        p.at(pc(0x32ad9eu));
    }
    const auto restored = p.pop(pc(0x32ada0u));
    physics_step_detail::w(state.memory, state.observe, pc(0x32ada0u), state.fs_base, 4, restored);
    p.at(pc(0x32ada7u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
    g[edi] = p.pop(pc(0x32adaau));
    g[esi] = p.pop(pc(0x32adabu));
    g[ebx] = p.pop(pc(0x32adacu));
    p.ret(pc(0x32adadu), 0);
}

} // namespace halo2::native_tu15_crt_exit::unwind
