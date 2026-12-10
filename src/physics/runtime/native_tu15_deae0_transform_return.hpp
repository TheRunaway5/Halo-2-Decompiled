#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_transform_return {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

// Publish the effect's transformed vectors after the original body-position
// and animation descriptor calls have returned.
template<class Invoke>
bool run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_TRANSFORM_RETURN");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    auto &gp = state.gp;
    const auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto load = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return physics_step_detail::r(state.memory, address, 4);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    };
    gp[ecx] = load(0xdf58eu, gp[esp] + 0xa8u);
    at(0xdf595u); gp[edi] = gp[esp] + 0x2cu;
    at(0xdf599u); gp[eax] = state.flags.logic(0u, 4);
    push(0xdf59bu, 0xdf5a0u);
    invoke(0x1d8b20u, 0xdf59bu, false);

    at(0xdf5a0u); gp[eax] = gp[esp] + 0xa0u;
    at(0xdf5a7u); gp[ecx] = gp[ebp];
    push(0xdf5a9u, 0xdf5aeu);
    invoke(0x1d57c0u, 0xdf5a9u, false);

    gp[eax] = load(0xdf5aeu, gp[eax]);
    at(0xdf5b0u); gp[edx] = gp[edi];
    push(0xdf5b2u, gp[edx]);
    push(0xdf5b3u, gp[eax]);
    gp[eax] = load(0xdf5b4u, gp[esp] + 0x11cu);
    at(0xdf5bbu); gp[ecx] = gp[ebx];
    at(0xdf5bdu); gp[edx] = gp[esi];
    push(0xdf5bfu, 0xdf5c4u);
    invoke(0x1eeaa0u, 0xdf5bfu, false);

    if (!state.try_pop_registers<edi, esi, ebp, ebx>(0xdf5c7u)) {
        at(0xdf5c4u); gp[edi] = state.pop();
        at(0xdf5c5u); gp[esi] = state.pop();
        at(0xdf5c6u); gp[ebp] = state.pop();
        at(0xdf5c7u); gp[ebx] = state.pop();
    }
    at(0xdf5c8u);
    gp[esp] = state.flags.plus(gp[esp], 0xfcu, 4);
    at(0xdf5ceu);
    (void)state.pop();
    gp[esp] += 8u;
    return true;
}
} // namespace halo2::native_deae0_transform_return
