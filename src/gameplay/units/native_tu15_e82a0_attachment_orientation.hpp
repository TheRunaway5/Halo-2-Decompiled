#pragma once

#include "physics/runtime/native_tu15_frame_perpendicular.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_e82a0_attachment_orientation {
using physics_world_runtime_detail::WorldState;

template<class Dispatch>
bool run(WorldState &state, Dispatch dispatch) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_ATTACHMENT_ORIENTATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;
    if (!native_frame_perpendicular::transfer_live(state, 0xe8397u, 0xe839cu)) {
        state.instruction_literal(0xe8397u);
        native_two_bone_solve::push_word(state, 0xe8397u, 0xe839cu);
        dispatch(0x11fa50u, 0xe8397u, false);
    }

    // The basis returned in EDX and both stack-relative addresses are arguments
    // to the original orientation constraint. Each offset uses the current ESP.
    state.instruction_literal(0xe839cu);
    ecx = edx;
    state.instruction_literal(0xe839eu);
    native_two_bone_solve::push_word(state, 0xe839eu, ecx);
    state.instruction_literal(0xe839fu);
    edx = esp + 0x48u;
    state.instruction_literal(0xe83a3u);
    native_two_bone_solve::push_word(state, 0xe83a3u, edx);
    state.instruction_literal(0xe83a4u);
    eax = esp + 0x18u;
    state.instruction_literal(0xe83a8u);
    native_two_bone_solve::push_word(state, 0xe83a8u, eax);
    state.instruction_literal(0xe83a9u);
    eax = edi;
    state.instruction_literal(0xe83abu);
    native_two_bone_solve::push_word(state, 0xe83abu, 0xe83b0u);
    dispatch(0xe18d0u, 0xe83abu, false);
    return true;
}
} // namespace halo2::native_e82a0_attachment_orientation
