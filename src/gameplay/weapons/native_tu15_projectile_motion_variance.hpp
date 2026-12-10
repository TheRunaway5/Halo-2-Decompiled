#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_motion_variance {

template<class State, class Rotate>
void rotate_if_needed(State &state, Rotate &&rotate) {
    using namespace physics_step_detail;
    auto &gp = state.gp;
    auto &x = state.xmm;
    const auto at = [&](unsigned pc) { state.instruction_literal(pc); };
    const auto push = [&](unsigned pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    };

    at(0x10050bu); gp[2] = r(state.memory, gp[4] + 0x14u, 4);
    at(0x10050fu); x[0] = _mm_set_ss(f(r(state.memory, gp[2] + 0x38u, 4)));
    at(0x100514u); state.flags.scalar_compare(x[0], x[5], false);
    at(0x100517u);
    if (state.flags.cf || state.flags.zf) return;

    at(0x100519u); gp[7] = r(state.memory, 0x4f3cd8u, 4);
    at(0x10051fu); gp[0] = gp[2];
    at(0x100521u); gp[1] = r(state.memory, gp[0] + 0x38u, 4);
    push(0x100524u, gp[1]);
    push(0x100525u, 0u);
    at(0x100527u); gp[0] = gp[6];
    at(0x100529u); gp[1] = gp[6];
    push(0x10052bu, 0x100530u);
    rotate(state);
    at(0x100530u); x[5] = _mm_setzero_ps();
}

inline bool needs_speed_variance(physics_world_runtime_detail::WorldState &state) {
    using namespace physics_step_detail;
    auto &gp = state.gp;
    state.instruction_literal(0x100533u);
    gp[2] = r(state.memory, gp[4] + 0x14u, 4);
    state.instruction_literal(0x100537u);
    state.xmm[0] = _mm_set_ss(f(r(state.memory, gp[2] + 0x3cu, 4)));
    state.instruction_literal(0x10053cu);
    state.flags.scalar_compare(state.xmm[0], state.xmm[5], true);
    state.instruction_literal(0x10053fu);
    state.set(0, state.flags.bits() | 2u, 1, 8);
    state.instruction_literal(0x100540u);
    state.flags.logic(state.reg(0, 1, 8) & 0x44u, 1);
    state.instruction_literal(0x100543u);
    return state.flags.pf;
}

inline void reset_unhandled_response(physics_world_runtime_detail::WorldState &state) {
    using namespace physics_step_detail;
    auto &gp = state.gp;
    const auto read = [&](unsigned pc, std::uint32_t address) {
        state.instruction_literal(pc);
        return r(state.memory, address, 4);
    };
    const auto save = [&](unsigned pc, unsigned offset, std::uint32_t value) {
        state.instruction_literal(pc);
        w(state.memory, state.observe, pc, gp[0] + offset, 4, value);
    };
    gp[2] = read(0x1006afu, 0x474d04u);
    gp[1] = read(0x1006b5u, gp[2]);
    state.instruction_literal(0x1006b7u);
    gp[0] = gp[6];
    save(0x1006b9u, 0u, gp[1]);
    gp[1] = read(0x1006bbu, gp[2] + 4u);
    save(0x1006beu, 4u, gp[1]);
    gp[2] = read(0x1006c1u, gp[2] + 8u);
    save(0x1006c4u, 8u, gp[2]);
    state.instruction_literal(0x1006c7u);
}

} // namespace halo2::native_projectile_motion_variance
