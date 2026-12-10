#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_attacker_amount {

template<class State, class ObservePc>
class DamageAttackerAmount {
public:
    DamageAttackerAmount(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Lookup, class ActorModifier>
    void apply(Lookup lookup, ActorModifier modify_actor) {
        push(0xdc145u, gp()[edi]);
        push(0xdc146u, unit_type_mask);
        push(0xdc148u, image_address(0xdb1fdu, 0xdc14du));
        lookup(state_);
        mark(0xdc14du);
        gp()[edi] = gp()[eax];
        mark(0xdc14fu);
        flags().logic(gp()[edi], 4);
        mark(0xdc151u);
        if (!flags().zf) {
            resolve_source_unit();
            apply_actor_modifier(modify_actor);
            suppress_campaign_damage();
            pop(0xdc1e5u, ebp);
        }
        pop(0xdc1e6u, edi);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t unit_type_mask = 3u;
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm() { return state_.xmm; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        const auto site = observe_pc_(actual - 0xf50u, actual);
        if (state_.services.instruction) state_.services.instruction(site);
        return site;
    }
    std::uint32_t read(std::uint32_t address, unsigned size = 4) {
        return physics_step_detail::r(state_.memory, address, size);
    }
    void push(std::uint32_t pc, std::uint32_t value) { state_.push(mark(pc), value); }
    void pop(std::uint32_t pc, Register destination) {
        mark(pc);
        gp()[destination] = state_.pop();
    }

    void resolve_source_unit() {
        mark(0xdc157u);
        gp()[eax] = read(gp()[edi] + 0x24cu);
        mark(0xdc15du);
        flags().minus(gp()[eax], none, 4);
        push(0xdc160u, gp()[ebp]);
        mark(0xdc161u);
        gp()[ebp] = read(image_address(0x4e78d0u, 0x4ecbd0u));
        mark(0xdc167u);
        if (flags().zf) return;

        mark(0xdc169u);
        gp()[ecx] = read(gp()[ebp] + 0x44u);
        mark(0xdc16cu);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xdc171u);
        gp()[eax] *= 3u;
        mark(0xdc174u);
        gp()[edi] = read(gp()[ecx] + gp()[eax] * 4u + 8u);
    }

    template<class ActorModifier>
    void apply_actor_modifier(ActorModifier &modify_actor) {
        mark(0xdc178u);
        gp()[ecx] = read(gp()[edi] + 0x12cu);
        mark(0xdc17eu);
        flags().minus(gp()[ecx], none, 4);
        mark(0xdc181u);
        if (flags().zf) return;

        push(0xdc183u, gp()[esi]);
        mark(0xdc184u);
        gp()[edx] = gp()[esp] + 0x14u;
        push(0xdc188u, image_address(0xdb23du, 0xdc18du));
        modify_actor(state_);
        mark(0xdc18du);
        xmm()[1] = _mm_set_ss(physics_step_detail::f(read(gp()[esp] + 0x10u)));
    }

    void suppress_campaign_damage() {
        mark(0xdc193u);
        gp()[edx] = read(image_address(0x4edf18u, 0x4f3218u));
        mark(0xdc199u);
        flags().minus(read(gp()[edx] + 8u), 1, 4);
        mark(0xdc19du);
        if (!flags().zf) return;

        mark(0xdc19fu);
        gp()[ecx] = read(gp()[ebp] + 0x44u);
        mark(0xdc1a2u);
        gp()[eax] = gp()[ebx];
        mark(0xdc1a4u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xdc1a9u);
        gp()[eax] *= 3u;
        mark(0xdc1acu);
        gp()[eax] = read(gp()[ecx] + gp()[eax] * 4u + 8u);
        mark(0xdc1b0u);
        state_.set(ecx, read(gp()[eax] + 0xaau, 1), 1, 0);
        mark(0xdc1b6u);
        gp()[edx] = 1;
        mark(0xdc1bbu);
        gp()[edx] = flags().shift(gp()[edx], gp()[ecx] & 0xffu, 4);
        mark(0xdc1bdu);
        flags().logic(gp()[edx] & unit_type_mask, 1);
        mark(0xdc1c0u);
        if (flags().zf) return;

        mark(0xdc1c2u);
        gp()[eax] = read(gp()[eax] + 0x134u);
        mark(0xdc1c8u);
        gp()[eax] = flags().right(gp()[eax], 31, 4, false);
        mark(0xdc1cbu);
        flags().logic(gp()[eax] & 1u, 1);
        mark(0xdc1cdu);
        if (flags().zf) return;

        mark(0xdc1cfu);
        flags().minus(read(gp()[edi] + 0x138u, 2), 1, 2);
        mark(0xdc1d7u);
        if (flags().zf) return;

        mark(0xdc1d9u);
        xmm()[0] = _mm_setzero_ps();
        const auto site = mark(0xdc1dcu);
        physics_step_detail::w(state_.memory, state_.observe, site, gp()[esp] + 0x10u, 4, 0);
        mark(0xdc1e2u);
        xmm()[1] = xmm()[0];
    }
};

} // namespace halo2::native_tu15_damage_attacker_amount
