#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_attachment_orientation {
template<class State, class Basis, class Constraint>
bool run(State &state, Basis basis, Constraint constraint) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ATTACHMENT_ORIENTATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;
    const auto native_site = [&state](std::uint32_t pc) { state.instruction_literal(pc); };
    native_site(0xdf1cdu);
    native_two_bone_solve::push_word(state, 0xdf1cdu, 0xdf1d2u);
    basis(state);

    // The first child leaves the generated basis in the caller's EDX buffer.
    // Each stack-relative address uses ESP after the preceding push.
    native_site(0xdf1d2u);
    ecx = edx;
    native_site(0xdf1d4u);
    native_two_bone_solve::push_word(state, 0xdf1d4u, ecx);
    native_site(0xdf1d5u);
    edx = esp + 0x30u;
    native_site(0xdf1d9u);
    native_two_bone_solve::push_word(state, 0xdf1d9u, edx);
    native_site(0xdf1dau);
    eax = esp + 0x50u;
    native_site(0xdf1deu);
    native_two_bone_solve::push_word(state, 0xdf1deu, eax);
    native_site(0xdf1dfu);
    eax = esi;
    native_site(0xdf1e1u);
    native_two_bone_solve::push_word(state, 0xdf1e1u, 0xdf1e6u);
    constraint(state);
    return true;
}
} // namespace halo2::native_deae0_attachment_orientation
