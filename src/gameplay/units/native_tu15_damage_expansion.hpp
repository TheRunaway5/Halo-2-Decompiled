#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_expansion {

template<class State, class ObservePc, bool LiveLiteral = false>
class DamageExpansion {
public:
    DamageExpansion(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Direction, class TeamPolicy>
    void apply(Direction direction, TeamPolicy team_policy) {
        if (!primary_receiver() || !direction_allows(direction) || !team_allows(team_policy)) return;

        mark(0xda524u);
        state_.set(ecx, read(gp()[ebp] + 0x84u, 1), 1, 0);
        mark(0xda52au);
        state_.set(ecx, flags().logic(state_.reg(ecx, 1, 0) & 0x3fu, 1), 1, 0);
        mark(0xda52du);
        state_.set(ecx, flags().logic(state_.reg(ecx, 1, 0) | 0x80u, 1), 1, 0);
        mark(0xda530u);
        state_.set(ebx, 1, 1, 0);
        const auto site = mark(0xda532u);
        physics_step_detail::w(state_.memory, state_.observe, site, gp()[ebp] + 0x84u, 1,
                               state_.reg(ecx, 1, 0));
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return LiveLiteral || state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        if constexpr (LiveLiteral) {
            state_.instruction_literal(actual);
            return actual;
        } else {
            const auto site = observe_pc_(actual - 0xf50u, actual);
            if (state_.services.instruction) state_.services.instruction(site);
            return site;
        }
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }

    bool primary_receiver() {
        mark(0xda4a2u);
        gp()[edi] = read(gp()[esp] + 0x1cu);
        mark(0xda4a6u);
        flags().logic(gp()[edi], 4);
        mark(0xda4a8u);
        if (!flags().zf) return false;

        mark(0xda4aeu);
        gp()[esi] = read(gp()[esp] + 0x18u);
        mark(0xda4b2u);
        flags().minus(read(gp()[esi] + 0x14u), 0xffffffffu, 4);
        mark(0xda4b6u);
        if (!flags().zf) return false;

        mark(0xda4bcu);
        gp()[eax] = read(gp()[ebp] + 4u);
        mark(0xda4bfu);
        flags().logic(state_.reg(eax, 1, 8) & 2u, 1);
        mark(0xda4c2u);
        if (!flags().zf) return false;

        mark(0xda4c4u);
        gp()[edx] = read(gp()[esp] + 0x20u);
        mark(0xda4c8u);
        flags().minus(read(gp()[edx], 2), 2, 2);
        mark(0xda4ccu);
        return flags().zf;
    }

    template<class Direction>
    bool direction_allows(Direction &direction) {
        mark(0xda4ceu);
        gp()[eax] = gp()[ebp] + 0x3cu;
        state_.push(mark(0xda4d1u), gp()[eax]);
        mark(0xda4d2u);
        gp()[eax] = read(gp()[esp] + 0x74u + gp()[edi] * 4u);
        state_.push(mark(0xda4d6u), gp()[eax]);
        state_.push(mark(0xda4d7u), image_address(0xd958cu, 0xda4dcu));
        direction(state_);
        mark(0xda4dcu);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda4deu);
        if (flags().zf) return false;

        mark(0xda4e0u);
        state_.set(ecx, read(gp()[esi] + 0x10au, 1), 1, 0);
        mark(0xda4e6u);
        state_.set(ecx, flags().right(state_.reg(ecx, 1, 0), 7, 1, false), 1, 0);
        mark(0xda4e9u);
        flags().logic(state_.reg(ecx, 1, 0) & 1u, 1);
        mark(0xda4ecu);
        return flags().zf;
    }

    template<class TeamPolicy>
    bool team_allows(TeamPolicy &team_policy) {
        mark(0xda4eeu);
        gp()[edx] = read(image_address(0x4e78d0u, 0x4ecbd0u));
        mark(0xda4f4u);
        gp()[eax] = read(gp()[edx] + 0x44u);
        mark(0xda4f7u);
        gp()[ecx] = read(gp()[esp] + 0x30u);
        mark(0xda4fbu);
        gp()[esi] = gp()[eax] + gp()[ecx];
        mark(0xda4feu);
        state_.set(ecx, read(gp()[esi] + 3u, 1), 1, 0);
        mark(0xda501u);
        gp()[edx] = 1;
        mark(0xda506u);
        gp()[edx] = flags().shift(gp()[edx], state_.reg(ecx, 1, 0), 4);
        mark(0xda508u);
        flags().logic(state_.reg(edx, 1, 0) & 3u, 1);
        mark(0xda50bu);
        if (flags().zf) return true;

        mark(0xda50du);
        gp()[eax] = read(gp()[esi] + 8u);
        mark(0xda510u);
        state_.set(esi, read(gp()[eax] + 0x138u, 2), 2, 0);
        mark(0xda517u);
        state_.set(ecx, read(gp()[ebp] + 0x10u, 2), 2, 0);
        state_.push(mark(0xda51bu), image_address(0xd95d0u, 0xda520u));
        team_policy(state_);
        mark(0xda520u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda522u);
        return !flags().zf;
    }
};

template<class State, class Direction, class TeamPolicy>
void expand_live(State &state, Direction direction, TeamPolicy team_policy) {
    DamageExpansion<State, decltype(nullptr), true>{state, nullptr}.apply(direction, team_policy);
}

} // namespace halo2::native_tu15_damage_expansion
