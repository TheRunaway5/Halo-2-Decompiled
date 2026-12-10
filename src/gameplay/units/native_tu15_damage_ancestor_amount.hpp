#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_ancestor_amount {

template<class State, class ObservePc, class Multiply>
class DamageAncestorAmount {
public:
    DamageAncestorAmount(State &state, ObservePc observe_pc, Multiply multiply)
        : state_(state), observe_pc_(std::move(observe_pc)), multiply_(std::move(multiply)) {}

    template<class Transform>
    void apply(Transform transform) {
        mark(0xda538u);
        gp()[eax] = read(gp()[esp] + 0x2cu);
        mark(0xda53cu);
        gp()[edx] = gp()[edi] + 1u;
        mark(0xda53fu);
        flags().minus(gp()[edx], gp()[eax], 4);
        mark(0xda541u);
        if (flags().sf == flags().of) return;

        mark(0xda543u);
        gp()[ecx] = read(gp()[esp] + gp()[edi] * 4u + 0x74u);
        mark(0xda547u);
        gp()[eax] = read(gp()[esp] + gp()[edi] * 4u + 0x70u);
        mark(0xda54bu);
        gp()[edx] = gp()[ebp];
        const auto resume = native_tu15_damage_tail_observation::title_update(state_, observe_pc_) ? 0xda552u : 0xd9602u;
        state_.push(mark(0xda54du), resume);
        transform(state_);

        mark(0xda552u);
        const auto amount = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(gp()[esp] + 0x28u))));
        state_.xmm[0] = multiply_(state_.xmm[0], amount);
        const auto site = mark(0xda558u);
        const auto scaled = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(state_.xmm[0])));
        physics_step_detail::w(state_.memory, state_.observe, site, gp()[esp] + 0x50u, 4, scaled);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;
    Multiply multiply_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    std::uint32_t read(std::uint32_t address) {
        return physics_step_detail::r(state_.memory, address, 4);
    }
};

} // namespace halo2::native_tu15_damage_ancestor_amount
