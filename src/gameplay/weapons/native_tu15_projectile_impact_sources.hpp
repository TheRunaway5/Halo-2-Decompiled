#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_impact_sources {
namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void publish(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    }
    static std::uint32_t signed_half(std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void copy_damage_owner() {
        gp[2] = read(0xbe1c0u, 0x4ecbd0u);
        gp[2] = read(0xbe1c6u, gp[2] + 0x44u);
        at(0xbe1c9u); gp[0] = flags.logic(gp[0] & 0xffffu, 4);
        at(0xbe1ceu); gp[0] *= 3u;
        gp[0] = read(0xbe1d1u, gp[2] + gp[0] * 4u + 8u);
        gp[2] = read(0xbe1d5u, gp[0] + 0xc8u);
        publish(0xbe1dbu, gp[1] + 4u, 4, gp[2]);
        gp[2] = read(0xbe1deu, gp[0] + 0xc4u);
        publish(0xbe1e4u, gp[1], 4, gp[2]);
        state.set(0, read(0xbe1e6u, gp[0] + 0xc2u, 2), 2, 0);
        publish(0xbe1edu, gp[1] + 8u, 2, state.reg(0, 2, 0));
        at(0xbe1f1u); (void)state.pop();
    }

    void find_linked_effect() {
        gp[1] = read(0x102410u, 0x4ecbd0u);
        gp[2] = read(0x102416u, gp[1] + 0x44u);
        at(0x102419u); gp[0] = flags.logic(gp[0] & 0xffffu, 4);
        at(0x10241eu); gp[0] *= 3u;
        gp[2] = read(0x102421u, gp[2] + gp[0] * 4u + 8u);
        gp[1] = read(0x102425u, gp[2] + 0x14cu);
        at(0x10242bu); gp[0] = flags.logic(0xffffffffu, 4);
        at(0x10242eu); flags.minus(gp[1], 0xffffffffu, 4);
        at(0x102431u);
        if (!flags.zf) {
            at(0x102433u); native_two_bone_solve::push_word(state, 0x102433u, gp[6]);
            gp[6] = signed_half(read(0x102434u, gp[2] + 0x11eu, 2));
            at(0x10243bu); gp[6] = flags.plus(gp[6], gp[2], 4);
            at(0x10243du); flags.logic(gp[1], 4);
            at(0x10243fu);
            if (flags.sf == flags.of) {
                gp[2] = signed_half(read(0x102441u, gp[2] + 0x11cu, 2));
                at(0x102448u); gp[2] = flags.right(gp[2], 3u, 4, false);
                at(0x10244bu); flags.minus(gp[1], gp[2], 4);
                at(0x10244du);
                if (flags.sf != flags.of) {
                    const auto record_type = read(0x10244fu, gp[6] + gp[1] * 8u, 1);
                    flags.minus(record_type, 3u, 1);
                    at(0x102453u);
                    if (flags.zf) gp[0] = read(0x102455u, gp[6] + gp[1] * 8u + 4u);
                }
            }
            at(0x102459u); gp[6] = state.pop();
        }
        at(0x10245au); (void)state.pop();
    }
};
} // namespace detail

inline void copy_damage_owner(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).copy_damage_owner(); }
inline void find_linked_effect(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).find_linked_effect(); }

} // namespace halo2::native_projectile_impact_sources
