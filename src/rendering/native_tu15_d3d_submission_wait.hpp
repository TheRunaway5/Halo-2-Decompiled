#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_d3d_submission_wait_detail {
inline constexpr std::uint32_t entry = 0x404d10u;
inline constexpr std::uint32_t flush_call = 0x404d27u;
inline constexpr std::uint32_t flush_owner = 0x404ec0u;

// EDX is the actual D3D device. The live continuation receives the original
// saved ESI, selected push cursor and flags before the flush CALL.
template<class State, class ContinueWithDevice>
void run(State &state, ContinueWithDevice continue_with_device) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;

    state.instruction_literal(entry);
    eax = r(state.memory, edx + 8u);
    state.instruction_literal(0x404d13u);
    state.flags.logic(eax & 4u, 1);
    state.instruction_literal(0x404d15u);
    const auto saved_esi = esp - 4u;
    w(state.memory, state.observe, 0x404d15u, saved_esi, 4, esi);
    esp = saved_esi;
    state.instruction_literal(0x404d16u);
    if (!state.flags.zf) {
        state.instruction_literal(0x404d18u);
        esi = r(state.memory, edx + 0x770u);
        state.instruction_literal(0x404d1eu);
    } else {
        state.instruction_literal(0x404d20u);
        esi = r(state.memory, edx);
    }
    state.instruction_literal(0x404d22u);
    state.flags.logic((eax >> 8u) & 0x20u, 1);
    state.instruction_literal(0x404d25u);
    if (state.flags.zf) {
        state.instruction_literal(flush_call);
        continue_with_device(state);
        return;
    }

    state.instruction_literal(0x404d78u);
    eax = r(state.memory, edx);
    state.instruction_literal(0x404d7au);
    eax = state.flags.logic(eax & 0x0fffffffu, 4);
    state.instruction_literal(0x404d7fu);
    ecx = 0x411560u;
    state.instruction_literal(0x404d84u);
    ecx = state.flags.minus(ecx, 0x40u, 4);
    state.instruction_literal(0x404d87u);
    w(state.memory, state.observe, 0x404d87u, edx + 0x1c20u, 4, ecx);
    state.instruction_literal(0x404d8du);
    w(state.memory, state.observe, 0x404d8du, ecx + 0x40u, 4, eax);
    state.instruction_literal(0x404d90u);
    ecx = r(state.memory, edx + 0x1c20u);
    state.instruction_literal(0x404d96u);
    w(state.memory, state.observe, 0x404d96u, ecx + 0x44u, 4, eax);
    state.instruction_literal(0x404d99u);
    eax = r(state.memory, edx + 0x2cu);
    state.instruction_literal(0x404d9cu);
    ecx = r(state.memory, edx + 0x30u);
    state.instruction_literal(0x404d9fu);
    eax = state.flags.minus(eax, 2u, 4);
    state.instruction_literal(0x404da2u);
    w(state.memory, state.observe, 0x404da2u, ecx, 4, eax);
    state.instruction_literal(0x404da4u);
    eax = r(state.memory, edx + 0x2478u);
    state.instruction_literal(0x404daau);
    w(state.memory, state.observe, 0x404daau, edx + 0x1de4u, 4, eax);
    state.instruction_literal(0x404db0u);
    esi = state.pop();
    state.instruction_literal(0x404db1u);
    state.pop();
}
} // namespace halo2::native_d3d_submission_wait_detail
