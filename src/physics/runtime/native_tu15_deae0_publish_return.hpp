#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_publish_return {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

// Keep the source effect-record writer at its original dispatch boundary.
// The caller then unwinds its own four saved registers and RET 8 frame.
template<class Invoke>
bool run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_PUBLISH_RETURN");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    auto &gp = state.gp;
    const auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto load = [&](std::uint32_t pc, std::uint32_t offset, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, gp[esp] + offset, width);
    };
    state.set(edx, load(0xdf542u, 0x13u, 1), 1);
    gp[eax] = load(0xdf546u, 0x114u);
    state.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(load(0xdf54du, 0x14u))));
    at(0xdf553u);
    gp[ecx] = gp[esp] + 0x8cu;
    at(0xdf55au);
    native_two_bone_solve::push_word(state, 0xdf55au, gp[ecx]);
    at(0xdf55bu);
    gp[ecx] = gp[esp] + 0x40u;
    at(0xdf55fu);
    native_two_bone_solve::push_word(state, 0xdf55fu, 0xdf564u);
    invoke(0x1eeb00u, 0xdf55fu, false);

    if (!state.try_pop_registers<edi, esi, ebp, ebx>(0xdf567u)) {
        at(0xdf564u); gp[edi] = state.pop();
        at(0xdf565u); gp[esi] = state.pop();
        at(0xdf566u); gp[ebp] = state.pop();
        at(0xdf567u); gp[ebx] = state.pop();
    }
    at(0xdf568u);
    gp[esp] = state.flags.plus(gp[esp], 0xfcu, 4);
    at(0xdf56eu);
    (void)state.pop();
    gp[esp] += 8u;
    return true;
}
} // namespace halo2::native_deae0_publish_return
