#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_reporting_aftermath {

template<class State, class ObservePc>
class DamageReportingAftermath {
public:
    DamageReportingAftermath(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Aftermath>
    void apply(Aftermath aftermath) {
        if (!needs_aftermath()) return;

        mark(0xda794u);
        gp()[eax] = read(gp()[esp] + 0x62u);
        mark(0xda798u);
        gp()[ecx] = read(gp()[esp] + 0x60u);
        mark(0xda79cu);
        gp()[edx] = read(gp()[esp] + 0x10cu);
        push(0xda7a3u, gp()[eax]);
        push(0xda7a4u, gp()[ecx]);
        push(0xda7a5u, gp()[edx]);
        push(0xda7a6u, native_tu15_damage_tail_observation::title_update(state_, observe_pc_) ? 0xda7abu : 0xd985bu);
        aftermath(state_);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    void push(std::uint32_t actual, std::uint32_t value) { state_.push(mark(actual), value); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }

    bool needs_aftermath() {
        mark(0xda777u);
        gp()[edx] = read(gp()[esp] + 0x18u);
        mark(0xda77bu);
        flags().minus(read(gp()[edx] + 0xb4u), 0xffffffffu, 4);
        mark(0xda782u);
        if (flags().zf) return false;

        mark(0xda784u);
        flags().minus(read(gp()[esp] + 0x60u, 2), 0, 2);
        mark(0xda78au);
        if (!flags().zf) return true;

        mark(0xda78cu);
        flags().minus(read(gp()[esp] + 0x62u, 2), 0, 2);
        mark(0xda792u);
        return !flags().zf;
    }
};

} // namespace halo2::native_tu15_damage_reporting_aftermath
