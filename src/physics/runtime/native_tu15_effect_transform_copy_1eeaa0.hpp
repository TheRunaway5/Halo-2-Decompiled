#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_effect_transform_copy_1eeaa0 {
using physics_world_runtime_detail::WorldState;

// TU1.5 1EEAA0. Copy the three transform rows in dword order before
// enabling the record. Sources may overlap the record or saved registers.
inline void run(WorldState &state) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;
    const auto native_site = [&state](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto read_word = [&state](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address, 4u);
    };
    const auto store = [&state](std::uint32_t pc, std::uint32_t address,
                                std::uint32_t value, unsigned width = 4u) {
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    };

    native_site(0x1eeaa0u);
    native_two_bone_solve::push_word(state, 0x1eeaa0u, ebx);
    native_site(0x1eeaa1u);
    native_two_bone_solve::push_word(state, 0x1eeaa1u, esi);
    native_site(0x1eeaa2u);
    esi = read_word(esp + 0x10u);
    native_site(0x1eeaa6u);
    native_two_bone_solve::push_word(state, 0x1eeaa6u, edi);
    native_site(0x1eeaa7u);
    edi = read_word(esp + 0x10u);
    native_site(0x1eeaabu);
    store(0x1eeaabu, eax + 0x50u, edi);

    native_site(0x1eeaaeu);
    ebx = read_word(esi);
    native_site(0x1eeab0u);
    edi = eax + 0x2cu;
    native_site(0x1eeab3u);
    store(0x1eeab3u, edi, ebx);
    native_site(0x1eeab5u);
    ebx = read_word(esi + 4u);
    native_site(0x1eeab8u);
    store(0x1eeab8u, edi + 4u, ebx);
    native_site(0x1eeabbu);
    esi = read_word(esi + 8u);
    native_site(0x1eeabeu);
    store(0x1eeabeu, edi + 8u, esi);

    native_site(0x1eeac1u);
    edi = read_word(edx);
    native_site(0x1eeac3u);
    esi = eax + 0x38u;
    native_site(0x1eeac6u);
    store(0x1eeac6u, esi, edi);
    native_site(0x1eeac8u);
    edi = read_word(edx + 4u);
    native_site(0x1eeacbu);
    store(0x1eeacbu, esi + 4u, edi);
    native_site(0x1eeaceu);
    edx = read_word(edx + 8u);
    native_site(0x1eead1u);
    store(0x1eead1u, esi + 8u, edx);

    native_site(0x1eead4u);
    esi = read_word(ecx);
    native_site(0x1eead6u);
    edx = eax + 0x44u;
    native_site(0x1eead9u);
    store(0x1eead9u, edx, esi);
    native_site(0x1eeadbu);
    esi = read_word(ecx + 4u);
    native_site(0x1eeadeu);
    store(0x1eeadeu, edx + 4u, esi);
    native_site(0x1eeae1u);
    ecx = read_word(ecx + 8u);

    native_site(0x1eeae4u);
    edi = state.pop();
    native_site(0x1eeae5u);
    esi = state.pop();
    native_site(0x1eeae6u);
    store(0x1eeae6u, edx + 8u, ecx);
    native_site(0x1eeae9u);
    store(0x1eeae9u, eax + 4u, 1u, 1u);
    native_site(0x1eeaedu);
    ebx = state.pop();
    native_site(0x1eeaeeu);
    (void)state.pop();
    esp += 8u;
}
} // namespace halo2::native_tu15_effect_transform_copy_1eeaa0
