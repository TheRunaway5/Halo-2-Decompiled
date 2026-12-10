#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_damage_material_lookup {

template<class State, class SelectPc>
void find(State &state, std::uint32_t globals_address, SelectPc &&select_pc) {
    using namespace physics_step_detail;
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto at = [&](unsigned pc) {
        const auto selected = select_pc(pc);
        if (state.services.instruction) state.services.instruction(selected);
        return selected;
    };
    const auto load = [&](unsigned pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    };

    gp[1] = load(0x18b480u, gp[4] + 4u);
    at(0x18b484u); gp[0] = flags.logic(0u, 4);
    at(0x18b486u); flags.minus(state.reg(1, 2, 0), 0xffffffffu, 2);
    at(0x18b48au);
    if (!flags.zf) {
        at(0x18b48cu); flags.logic(state.reg(1, 2, 0), 2);
        at(0x18b48fu);
        if (flags.sf == flags.of) {
            gp[2] = load(0x18b491u, globals_address);
            const auto push_site = at(0x18b497u);
            native_two_bone_solve::push_word(state, push_site, gp[6]);
            gp[6] = load(0x18b498u, gp[2] + 0x150u);
            at(0x18b49eu); gp[1] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp[1])));
            at(0x18b4a1u); flags.minus(gp[1], gp[6], 4);
            at(0x18b4a3u); gp[6] = state.pop();
            at(0x18b4a4u);
            if (flags.sf != flags.of) {
                gp[0] = load(0x18b4a6u, gp[2] + 0x154u);
                at(0x18b4acu); gp[1] = flags.product(gp[1], 0xb4u);
                at(0x18b4b2u); gp[1] = flags.plus(gp[1], gp[0], 4);
                at(0x18b4b4u); gp[0] = gp[1];
            }
        }
    }
    at(0x18b4b6u);
    state.pop();
    gp[4] += 4u;
}

} // namespace halo2::native_tu15_damage_material_lookup
