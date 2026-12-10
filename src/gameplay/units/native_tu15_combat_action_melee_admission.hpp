#pragma once

#include "gameplay/units/native_tu15_unit_effect_frame_setup.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_combat_action_melee_admission {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

inline std::uint32_t tag_index(WorldState &state, std::uint32_t value) {
    if (state.image == SourcePhysicsContactImage::TitleUpdate15)
        return native_unit_effect_frame_setup::shift_left<4>(state, value);
    return state.flags.shift(value, 4, 4);
}

class Admission {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;

    void at(std::uint32_t site) { state.instruction_literal(site); }

    std::uint32_t stack(std::uint32_t offset) const { return gp[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state.memory, address, width);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
    }

    void set_partner_mode() {
        gp[edx] = read(0xe815bu, gp[esi] + 0x44u);
        at(0xe815eu);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xe8163u);
        gp[eax] *= 3u;
        gp[eax] = read(0xe8166u, gp[edx] + gp[eax] * 4u + 8u);
        gp[edx] = read(0xe816au, gp[eax]);
        gp[eax] = read(0xe816cu, 0x4f0414u);
        at(0xe8171u);
        gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        at(0xe8177u);
        gp[edx] = tag_index(state, gp[edx]);
        gp[edx] = read(0xe817au, gp[eax] + gp[edx] + 8u);
        state.set(ebx, read(0xe817eu, gp[edx] + 0x12fu, 1), 1, 0);
        at(0xe8184u);
        state.set(ebx, flags.logic(state.reg(ebx, 1, 0) & 1u, 1), 1, 0);
    }

public:
    explicit Admission(WorldState &s) : state(s) {}

    void run() {
        at(0xe8110u);
        gp[esp] = flags.minus(gp[esp], 0x18u, 4);
        push(0xe8113u, gp[ebx]);
        push(0xe8114u, gp[ebp]);
        gp[ebp] = read(0xe8115u, stack(0x24u));
        at(0xe8119u);
        gp[eax] = gp[edi];
        at(0xe811bu);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        push(0xe8120u, gp[esi]);
        gp[esi] = read(0xe8121u, 0x4ecbd0u);
        gp[ecx] = read(0xe8127u, gp[esi] + 0x44u);
        at(0xe812au);
        gp[eax] *= 3u;
        gp[ecx] = read(0xe812du, gp[ecx] + gp[eax] * 4u + 8u);

        const auto slot = std::bit_cast<std::int8_t>(std::uint8_t(read(0xe8131u, gp[ecx] + 0x212u, 1)));
        state.set(edx, std::uint32_t(std::int32_t(slot)), 2, 0);
        at(0xe8139u);
        gp[eax] = flags.logic(0xffffffffu, 4);
        at(0xe813cu);
        flags.minus(state.reg(edx, 2, 0), 0xffffffffu, 2);
        at(0xe8140u);
        physics_step_detail::w(state.memory, state.observe, 0xe8140u, stack(0x28u), 4, 0xffffffffu);
        at(0xe8148u);
        if (!flags.zf) {
            at(0xe814au);
            const auto index = std::bit_cast<std::int16_t>(std::uint16_t(state.reg(edx, 2, 0)));
            gp[edx] = std::uint32_t(std::int32_t(index));
            gp[eax] = read(0xe814du, gp[ecx] + gp[edx] * 4u + 0x218u);
        }

        at(0xe8154u);
        state.set(ebx, flags.logic(0, 1), 1, 0);
        at(0xe8156u);
        flags.minus(gp[eax], 0xffffffffu, 4);
        at(0xe8159u);
        if (!flags.zf)
            set_partner_mode();
    }
};

inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_MELEE_ADMISSION_E8110");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;
    Admission(state).run();
    return true;
}
} // namespace halo2::native_combat_action_melee_admission
