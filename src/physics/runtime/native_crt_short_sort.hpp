#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_short_sort {

// The high element arrives in EAX. Stack arguments are the low element,
// width in bytes and comparator. The comparator is reloaded on each call.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void run(State& state, Route route) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto below_or_equal = [&] { return flags.cf || flags.zf; };
    const auto exchange = [&] {
        port.at(pc(0x32b533u)); g[ecx] = g[ebx];
        port.at(pc(0x32b535u)); g[ecx] = flags.minus(g[ecx], g[edi], 4);
        port.at(pc(0x32b537u)); g[esi] = g[ebp];
        port.at(pc(0x32b539u));
        do {
            port.at(pc(0x32b540u)); set_low_byte(g[ebx], read(g[eax], 1));
            port.at(pc(0x32b542u)); set_low_byte(g[edx], read(g[ecx] + g[eax], 1));
            port.at(pc(0x32b545u));
            physics_step_detail::w(state.memory, state.observe, pc(0x32b545u), g[ecx] + g[eax], 1, g[ebx]);
            port.at(pc(0x32b548u));
            physics_step_detail::w(state.memory, state.observe, pc(0x32b548u), g[eax], 1, g[edx]);
            port.at(pc(0x32b54au)); g[eax] = flags.increment(g[eax], 4, false);
            port.at(pc(0x32b54bu)); g[esi] = flags.increment(g[esi], 4, true);
            port.at(pc(0x32b54cu));
        } while (!flags.zf);
        port.at(pc(0x32b54eu)); g[ecx] = read(g[esp] + 0x14u);
    };

    port.at(pc(0x32b4f0u)); g[ecx] = read(g[esp] + 4u);
    push(0x32b4f4u, ebp);
    port.at(pc(0x32b4f5u)); g[ebp] = read(g[esp] + 0xcu);
    push(0x32b4f9u, edi);
    port.at(pc(0x32b4fau)); g[edi] = g[eax];
    port.at(pc(0x32b4fcu)); flags.minus(g[edi], g[ecx], 4);
    port.at(pc(0x32b4feu));
    if (!below_or_equal()) {
        push(0x32b500u, ebx);
        push(0x32b501u, esi);
        do {
            port.at(pc(0x32b502u)); g[esi] = g[ecx] + g[ebp];
            port.at(pc(0x32b505u)); flags.minus(g[esi], g[edi], 4);
            port.at(pc(0x32b507u)); g[ebx] = g[ecx];
            port.at(pc(0x32b509u));
            if (below_or_equal()) {
                port.at(pc(0x32b50bu));
                do {
                    push(0x32b510u, ebx);
                    push(0x32b511u, esi);
                    port.at(pc(0x32b512u));
                    const auto target = read(g[esp] + 0x24u);
                    native_crt_stack::push(state, pc(0x32b512u), pc(0x32b516u));
                    route(state, target, pc(0x32b512u));
                    port.at(pc(0x32b516u)); g[esp] = flags.plus(g[esp], 8u, 4);
                    port.at(pc(0x32b519u)); flags.logic(g[eax], 4);
                    port.at(pc(0x32b51bu));
                    if (!flags.zf && flags.sf == flags.of) {
                        port.at(pc(0x32b51du)); g[ebx] = g[esi];
                    }
                    port.at(pc(0x32b51fu)); g[esi] = flags.plus(g[esi], g[ebp], 4);
                    port.at(pc(0x32b521u)); flags.minus(g[esi], g[edi], 4);
                    port.at(pc(0x32b523u));
                } while (below_or_equal());
                port.at(pc(0x32b525u)); g[ecx] = read(g[esp] + 0x14u);
            }
            port.at(pc(0x32b529u)); flags.minus(g[ebx], g[edi], 4);
            port.at(pc(0x32b52bu)); g[eax] = g[edi];
            port.at(pc(0x32b52du));
            if (!flags.zf) {
                port.at(pc(0x32b52fu)); flags.logic(g[ebp], 4);
                port.at(pc(0x32b531u));
                if (!flags.zf) exchange();
            }
            port.at(pc(0x32b552u)); g[edi] = flags.minus(g[edi], g[ebp], 4);
            port.at(pc(0x32b554u)); flags.minus(g[edi], g[ecx], 4);
            port.at(pc(0x32b556u));
        } while (!below_or_equal());
        g[esi] = port.pop(pc(0x32b558u));
        g[ebx] = port.pop(pc(0x32b559u));
    }
    g[edi] = port.pop(pc(0x32b55au));
    g[ebp] = port.pop(pc(0x32b55bu));
    port.ret(pc(0x32b55cu), 0);
}

} // namespace halo2::native_crt_short_sort
