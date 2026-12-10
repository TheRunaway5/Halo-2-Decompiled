#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_effect_frame {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    std::uint32_t local(unsigned offset) const { return gp[4] + offset; }
    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void save(unsigned pc, unsigned offset, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, local(offset), width, value);
    }

    void resolve_attachment() {
        gp[0] = load(0x10077eu, 0x4ecbd0u);
        gp[1] = load(0x100783u, gp[0] + 0x44u);
        gp[2] = load(0x100786u, local(0x2cu));
        gp[0] = load(0x10078au, gp[1] + gp[2] + 8u);
        flags.minus(load(0x10078eu, gp[0] + 0xd4u), 0xffffffffu, 4);
        at(0x100795u); state.set(0, !flags.zf, 1, 0);
    }

    void select_effect() {
        at(0x1007bau); gp[2] = gp[0];
        at(0x1007bcu); gp[2] = flags.right(gp[2], 5u, 4, false);
        at(0x1007bfu); flags.logic(gp[2] & 1u, 1);
        at(0x1007c2u);
        if (!flags.zf) {
            save(0x1007d8u, 0x20u, 0u, 1);
            return;
        }
        at(0x1007c4u); gp[0] = flags.right(gp[0], 4u, 4, false);
        at(0x1007c7u); flags.logic(gp[0] & 1u, 1);
        at(0x1007c9u);
        if (flags.zf) {
            at(0x1007cbu); flags.minus(state.reg(1, 2, 0), 3u, 2);
            at(0x1007cfu);
            if (!flags.zf) {
                save(0x1007d8u, 0x20u, 0u, 1);
                return;
            }
        }
        save(0x1007d1u, 0x20u, 1u, 1);
        at(0x1007d6u);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void prepare_incident_direction() {
        gp[2] = load(0x100756u, local(0x38u));
        gp[1] = load(0x10075au, local(0x40u));
        gp[0] = load(0x10075eu, local(0x3cu));
        save(0x100762u, 0x4cu, gp[2]);
        gp[2] = load(0x100766u, 0x4f3218u);
        save(0x10076cu, 0x54u, gp[1]);
        state.set(1, load(0x100770u, gp[2] + 0xcu, 1), 1, 0);
        save(0x100773u, 0x50u, gp[0]);
        at(0x100777u); state.set(0, flags.logic(0u, 1), 1, 0);
        at(0x100779u); flags.minus(state.reg(1, 1, 0), 4u, 1);
        at(0x10077cu);
        if (flags.zf) resolve_attachment();
    }

    void prepare_basis_request() {
        gp[1] = load(0x100798u, local(0x10u));
        at(0x10079cu); flags.logic(state.reg(0, 1, 0), 1);
        gp[0] = load(0x10079eu, gp[3] + 0x12cu);
        save(0x1007a4u, 0x33u, flags.zf, 1);
        at(0x1007a9u); flags.logic(state.reg(1, 2, 0), 2);
        save(0x1007acu, 0x1bu, flags.zf, 1);
        at(0x1007b1u); flags.minus(state.reg(1, 2, 0), 3u, 2);
        save(0x1007b5u, 0x1au, flags.zf, 1);
        select_effect();
        gp[1] = load(0x1007ddu, 0x474d1cu);
        at(0x1007e3u); gp[0] = local(0x4cu);
    }

    void prepare_transform() {
        at(0x1007ecu); gp[0] = gp[5] + 0x28u;
        at(0x1007efu); native_two_bone_solve::push_word(state, 0x1007efu, gp[0]);
        at(0x1007f0u); gp[0] = local(0x184u);
        at(0x1007f7u); gp[2] = local(0x50u);
        at(0x1007fbu); gp[1] = gp[5] + 8u;
    }
};
} // namespace detail

inline void prepare_incident_direction(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).prepare_incident_direction();
}
inline void prepare_basis_request(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).prepare_basis_request();
}
inline void prepare_transform(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).prepare_transform();
}

} // namespace halo2::native_projectile_effect_frame
