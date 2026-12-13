#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_partition_temporary_abi.hpp"

namespace halo2::native_stack_probe_detail {

// The original probes each crossed page before moving the return word.
// Publish each instruction before reading its current operands.
template<bool Literal, SourcePhysicsContactImage Image, class State>
void run_observed(State &state) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto push = [&](std::uint32_t site, unsigned reg) {
        p.at(pc(site));
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto load = [&](std::uint32_t site, unsigned reg, std::uint32_t offset) {
        p.at(pc(site));
        g[reg] = physics_step_detail::r(state.memory, g[eax] + offset, 4);
    };
    p.at(pc(0x32a660u)); flags.logic(g[eax], 4);
    p.at(pc(0x32a662u));
    if (flags.zf) {
        p.ret(pc(0x32a678u), 0);
        return;
    }
    p.at(pc(0x32a664u)); flags.minus(g[eax], 0x1000u, 4);
    p.at(pc(0x32a669u));
    if (flags.cf) {
        p.at(pc(0x32a66bu)); g[eax] = flags.minus(0, g[eax], 4);
        p.at(pc(0x32a66du)); g[eax] = flags.plus(g[eax], g[esp], 4);
        p.at(pc(0x32a66fu)); g[eax] = flags.plus(g[eax], 4u, 4);
        p.at(pc(0x32a672u)); flags.logic(physics_step_detail::r(state.memory, g[eax], 4) & g[eax], 4);
        p.at(pc(0x32a674u)); std::swap(g[esp], g[eax]);
        load(0x32a675u, eax, 0);
        push(0x32a677u, eax);
        p.ret(pc(0x32a678u), 0);
        return;
    }

    push(0x32a679u, ecx);
    p.at(pc(0x32a67au)); g[ecx] = g[esp] + 8u;
    do {
        p.at(pc(0x32a67eu)); g[ecx] = flags.minus(g[ecx], 0x1000u, 4);
        p.at(pc(0x32a684u)); g[eax] = flags.minus(g[eax], 0x1000u, 4);
        p.at(pc(0x32a689u)); flags.logic(physics_step_detail::r(state.memory, g[ecx], 4) & g[eax], 4);
        p.at(pc(0x32a68bu)); flags.minus(g[eax], 0x1000u, 4);
        p.at(pc(0x32a690u));
    } while (!flags.cf);
    p.at(pc(0x32a692u)); g[ecx] = flags.minus(g[ecx], g[eax], 4);
    p.at(pc(0x32a694u)); g[eax] = g[esp];
    p.at(pc(0x32a696u)); flags.logic(physics_step_detail::r(state.memory, g[ecx], 4) & g[eax], 4);
    p.at(pc(0x32a698u)); g[esp] = g[ecx];
    load(0x32a69au, ecx, 0);
    load(0x32a69cu, eax, 4u);
    push(0x32a69fu, eax);
    p.ret(pc(0x32a6a0u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image, class State>
void run_complete(State &state) {
    if constexpr (!Literal) {
        // Raw providers previously admitted this observation-only cursor on
        // their fast path. Keep that policy while checking for trace changes
        // at each original instruction.
        if (state.services.instruction && native_partition_temporary_detail::admitted(state)) {
            run_observed<true, Image>(state);
            return;
        }
    }
    run_observed<Literal, Image>(state);
}

template<bool Literal, class State>
void run_vehicle_probe(State &state) {
    // The mixed vehicle unit reports the older canonical sites in both
    // images, even when the caller's return address is selected for TU1.5.
    run_complete<Literal, SourcePhysicsContactImage::MapPack11>(state);
}

} // namespace halo2::native_stack_probe_detail
