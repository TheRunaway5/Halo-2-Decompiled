#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_shield {

template<class State, class ObservePc>
class DamageShield {
public:
    DamageShield(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Shield, class Death>
    void apply(Shield shield, Death death) {
        if (!admitted()) return;

        mark(0xda587u);
        gp()[edx] = read(gp()[esp] + 0x1cu);
        mark(0xda58bu);
        state_.xmm[0] = _mm_setzero_ps();
        mark(0xda58eu);
        gp()[ebx] = read(gp()[esp] + 0x18u);
        mark(0xda592u);
        gp()[edi] = read(gp()[esp] + gp()[edx] * 4u + 0x70u);
        store(0xda596u, gp()[ebx] + 0xf0u, 0);
        push(0xda59eu, image_address(0xd9653u, 0xda5a3u));
        shield(state_);

        mark(0xda5a3u);
        state_.xmm[0] = _mm_setzero_ps();
        store(0xda5a6u, gp()[ebx] + 0xecu, 0);
        mark(0xda5aeu);
        gp()[eax] = read(gp()[ebp] + 4u);
        mark(0xda5b1u);
        gp()[eax] = flags().right(gp()[eax], 7, 4, false);
        mark(0xda5b4u);
        state_.set(eax, ~state_.reg(eax, 1, 0), 1, 0);
        push(0xda5b6u, 0);
        mark(0xda5b8u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffff01u, 4);
        push(0xda5bdu, gp()[eax]);
        mark(0xda5beu);
        gp()[eax] = gp()[ebp] + 8u;
        push(0xda5c1u, gp()[eax]);
        push(0xda5c2u, gp()[edi]);
        push(0xda5c3u, image_address(0xd9678u, 0xda5c8u));
        death(state_);

        mark(0xda5c8u);
        gp()[eax] = read(gp()[esp] + 0x64u);
        mark(0xda5ccu);
        gp()[edi] = read(gp()[esp] + 0x1cu);
        mark(0xda5d0u);
        gp()[eax] = flags().logic(gp()[eax] | 0x41u, 4);
        store(0xda5d3u, gp()[esp] + 0x64u, gp()[eax]);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return native_tu15_damage_tail_observation::title_update(state_, observe_pc_) ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        state_.push(mark(pc), value);
    }
    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        const auto site = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }

    bool admitted() {
        mark(0xda55eu);
        gp()[esi] = read(gp()[esp] + 0x24u);
        mark(0xda562u);
        flags().minus(read(gp()[esi], 1), 0, 1);
        mark(0xda565u);
        if (flags().sf) return false;

        mark(0xda567u);
        gp()[eax] = read(gp()[esp] + 0x18u);
        mark(0xda56bu);
        gp()[eax] = read(gp()[eax] + 0x10au, 2);
        mark(0xda572u);
        gp()[ecx] = gp()[eax];
        mark(0xda574u);
        gp()[ecx] = flags().right(gp()[ecx], 14, 4, false);
        mark(0xda577u);
        flags().logic(state_.reg(ecx, 1, 0) & 1u, 1);
        mark(0xda57au);
        if (!flags().zf) return false;

        mark(0xda57cu);
        flags().logic(state_.reg(ebx, 1, 0), 1);
        mark(0xda57eu);
        if (flags().zf) return false;

        mark(0xda580u);
        state_.set(eax, flags().right(state_.reg(eax, 1, 0), 2, 1, false), 1, 0);
        mark(0xda583u);
        flags().logic(state_.reg(eax, 1, 0) & 1u, 1);
        mark(0xda585u);
        return flags().zf;
    }
};

} // namespace halo2::native_tu15_damage_shield
