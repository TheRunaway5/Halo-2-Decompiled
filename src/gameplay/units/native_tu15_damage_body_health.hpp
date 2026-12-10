#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>

namespace halo2::native_tu15_damage_body_health {

template<class State, class ObservePc, class Multiply>
void apply(State &state, ObservePc observe_pc, Multiply multiply) {
    enum Register { ecx = 1, ebx = 3, esp = 4, ebp = 5 };
    auto &gp = state.gp;
    auto &xmm = state.xmm;
    auto &flags = state.flags;
    const auto at = [&](std::uint32_t pc) {
        native_tu15_damage_tail_observation::instruction(state, observe_pc, pc);
    };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto scalar = [&](std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(address))));
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        const auto site = native_tu15_damage_tail_observation::site(state, observe_pc, pc);
        physics_step_detail::w(state.memory, state.observe, site, address, 4,
                               std::bit_cast<std::uint32_t>(_mm_cvtss_f32(value)));
    };
    const auto health = gp[ebp] + 0xecu;

    at(0xdb33fu); xmm[1] = scalar(gp[esp] + 0x10u);
    store(0xdb345u, gp[esp] + 0xcu, xmm[0]);
    at(0xdb34bu); xmm[1] = multiply(xmm[1], xmm[0]);
    at(0xdb34fu); xmm[0] = scalar(health);
    at(0xdb357u); xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
    store(0xdb35bu, health, xmm[0]);

    at(0xdb363u); flags.minus(read(gp[ebx], 1), 0, 1);
    at(0xdb366u);
    if (!flags.sf) {
        at(0xdb368u); gp[ecx] = flags.logic(0, 4);
        at(0xdb36au); state.set(ecx, read(gp[ebp] + 0x10au, 2), 2, 0);
        at(0xdb371u); gp[ecx] = flags.right(gp[ecx], 14, 4, false);
        at(0xdb374u); flags.logic(state.reg(ecx, 1, 0) & 1u, 1);
        at(0xdb377u);
        if (flags.zf) return;
    }

    at(0xdb379u);
    const auto floor = state.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x46a0ecu : 0x46504cu;
    xmm[2] = scalar(floor);
    at(0xdb381u); flags.scalar_compare(xmm[2], xmm[0], false);
    at(0xdb384u);
    if (!flags.cf && !flags.zf) store(0xdb386u, health, xmm[2]);
}

} // namespace halo2::native_tu15_damage_body_health
