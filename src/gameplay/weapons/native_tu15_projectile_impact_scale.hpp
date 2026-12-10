#pragma once

#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_impact_scale {

inline void select(physics_world_runtime_detail::WorldState &state) {
    using namespace physics_step_detail;
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    const auto at = [&](unsigned pc) { state.instruction_literal(pc); };
    const auto read = [&](unsigned pc, std::uint32_t address) {
        at(pc);
        return _mm_set_ss(f(r(state.memory, address, 4)));
    };
    const auto save = [&](unsigned pc, unsigned source) {
        at(pc);
        w(state.memory, state.observe, pc, gp[4] + 0x1cu, 4, u(_mm_cvtss_f32(x[source])));
    };

    at(0x10070cu); gp[1] = r(state.memory, gp[4] + 0x14u, 4);
    at(0x100710u);
    const auto authored = std::uint16_t(r(state.memory, gp[1] + 0x34u, 2));
    gp[0] = std::uint32_t(std::bit_cast<std::int16_t>(authored));
    at(0x100714u); gp[0] = flags.minus(gp[0], 0u, 4);
    at(0x100717u);
    if (flags.zf) {
        x[0] = read(0x10074au, gp[4] + 0x28u);
        save(0x100750u, 0);
        return;
    }
    at(0x100719u); gp[0] = flags.increment(gp[0], 4, true);
    at(0x10071au);
    if (!flags.zf) return;

    x[0] = read(0x10071cu, gp[4] + 0x20u);
    x[0] = native_tu15_leaves::ordered_mul_ss(x[0], read(0x100722u, 0x46a7d4u));
    at(0x10072au); flags.scalar_compare(x[3], x[0], false);
    save(0x10072du, 0);
    at(0x100733u);
    if (!flags.cf && !flags.zf) {
        save(0x100735u, 3);
        at(0x10073bu);
        return;
    }
    at(0x10073du); flags.scalar_compare(x[0], x[4], false);
    at(0x100740u);
    if (!flags.cf && !flags.zf) {
        save(0x100742u, 4);
        at(0x100748u);
    }
}

} // namespace halo2::native_projectile_impact_scale
