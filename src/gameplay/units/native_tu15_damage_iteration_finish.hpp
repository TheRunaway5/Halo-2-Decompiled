#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_iteration_finish {

template<class State, class ObservePc>
class DamageIterationFinish {
public:
    DamageIterationFinish(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class BeginDeath>
    bool advance(BeginDeath begin_death) {
        if (needs_death()) {
            state_.push(mark(0xda7fau), gp()[ebx]);
            state_.push(mark(0xda7fbu), update() ? 0xda800u : 0xd98b0u);
            begin_death(state_);
        }

        mark(0xda800u);
        gp()[eax] = read(gp()[esp] + 0x1cu);
        mark(0xda804u);
        const auto carry = read(gp()[esp] + 0x50u);
        state_.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(carry)));
        mark(0xda80au);
        gp()[eax] = state_.flags.increment(gp()[eax], 4, true);
        const auto carry_store = mark(0xda80bu);
        physics_step_detail::w(state_.memory, state_.observe, carry_store, gp()[esp] + 0x28u, 4,
                               std::bit_cast<std::uint32_t>(_mm_cvtss_f32(state_.xmm[0])));
        const auto index_store = mark(0xda811u);
        physics_step_detail::w(state_.memory, state_.observe, index_store, gp()[esp] + 0x1cu, 4, gp()[eax]);
        mark(0xda815u);
        if (!state_.flags.sf) return true;

        mark(0xda81bu);
        gp()[esi] = state_.pop();
        return false;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    bool update() const { return native_tu15_damage_tail_observation::title_update(state_, observe_pc_); }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    bool needs_death() {
        mark(0xda7e7u);
        state_.flags.logic(read(gp()[esp] + 0x64u, 1) & 4u, 1);
        mark(0xda7ecu);
        if (state_.flags.zf) return false;

        mark(0xda7eeu);
        gp()[edx] = read(update() ? 0x4f3218u : 0x4edf18u);
        mark(0xda7f4u);
        state_.flags.minus(read(gp()[edx] + 0xcu, 1), 4, 1);
        mark(0xda7f8u);
        return !state_.flags.zf;
    }
};

} // namespace halo2::native_tu15_damage_iteration_finish
