#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_body_dispatch {

template<class State, class ObservePc>
class DamageBodyDispatch {
public:
    DamageBodyDispatch(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Regions, class Body>
    void apply(Regions regions, Body body) {
        if (!admits_body()) return;
        if (admits_regions()) apply_regions(regions);
        apply_body(body);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t actual) {
        native_tu15_damage_tail_observation::instruction(state_, observe_pc_, actual);
    }
    void push(std::uint32_t actual, std::uint32_t value) {
        const auto pc = native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
        state_.push(pc, value);
    }
    std::uint32_t return_address(std::uint32_t actual) const {
        return native_tu15_damage_tail_observation::title_update(state_, observe_pc_) ? actual : actual - 0xf50u;
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }

    bool admits_body() {
        mark(0xda681u);
        gp()[ecx] = read(gp()[esp] + 0x20u);
        mark(0xda685u);
        flags().logic(read(gp()[ecx] + 4u, 1) & 0x40u, 1);
        mark(0xda689u);
        if (!flags().zf) return false;

        mark(0xda68bu);
        flags().logic(gp()[edi], 4);
        mark(0xda68du);
        if (flags().zf) return true;

        mark(0xda68fu);
        state_.set(eax, read(gp()[esp] + 0x13u, 1), 1, 0);
        mark(0xda693u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda695u);
        if (flags().zf) return false;

        mark(0xda697u);
        gp()[edx] = read(gp()[esp] + 0x38u);
        mark(0xda69bu);
        flags().logic(read(gp()[edx], 1) & 2u, 1);
        mark(0xda69eu);
        return !flags().zf;
    }

    bool admits_regions() {
        mark(0xda6a0u);
        gp()[eax] = read(gp()[ebp] + 4u);
        mark(0xda6a3u);
        flags().logic(state_.reg(eax, 1, 0) & 1u, 1);
        mark(0xda6a5u);
        if (!flags().zf) return true;

        mark(0xda6a7u);
        flags().logic(state_.reg(eax, 1, 8) & 1u, 1);
        mark(0xda6aau);
        return !flags().zf;
    }

    template<class Regions>
    void apply_regions(Regions &regions) {
        mark(0xda6acu);
        gp()[ecx] = read(gp()[esp] + 0x50u);
        mark(0xda6b0u);
        gp()[eax] = gp()[esp] + 0x34u;
        push(0xda6b4u, gp()[eax]);
        mark(0xda6b5u);
        gp()[eax] = read(gp()[esp] + gp()[edi] * 4u + 0x74u);
        push(0xda6b9u, gp()[eax]);
        push(0xda6bau, gp()[ecx]);
        push(0xda6bbu, gp()[ebp]);
        push(0xda6bcu, return_address(0xda6c1u));
        regions(state_);
    }

    template<class Body>
    void apply_body(Body &body) {
        mark(0xda6c1u);
        gp()[edx] = read(gp()[esp] + 0x20u);
        mark(0xda6c5u);
        gp()[eax] = read(gp()[esp] + 0x1cu);
        mark(0xda6c9u);
        gp()[eax] = read(gp()[esp] + gp()[eax] * 4u + 0x70u);
        push(0xda6cdu, gp()[ebp]);
        push(0xda6ceu, gp()[edx]);
        push(0xda6cfu, gp()[eax]);
        mark(0xda6d0u);
        gp()[edi] = gp()[esp] + 0x40u;
        push(0xda6d4u, return_address(0xda6d9u));
        body(state_);
        mark(0xda6d9u);
        gp()[edi] = read(gp()[esp] + 0x1cu);
    }
};

} // namespace halo2::native_tu15_damage_body_dispatch
