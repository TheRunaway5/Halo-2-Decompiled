#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_report_delivery {

template<class State, class ObservePc>
class DamageReportDelivery {
public:
    DamageReportDelivery(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Deliver>
    void apply(Deliver deliver) {
        const bool update = native_tu15_damage_tail_observation::title_update(state_, observe_pc_);
        mark(0xda7c6u);
        gp()[ecx] = read(update ? 0x4f3218u : 0x4edf18u);
        mark(0xda7ccu);
        state_.flags.minus(read(gp()[ecx] + 0xcu, 1), 4, 1);
        mark(0xda7d0u);
        if (state_.flags.zf) {
            const auto site = mark(0xda7d2u);
            const auto address = gp()[esp] + 0xb4u;
            const auto flags = state_.flags.logic(read(address) & 0xfffffffeu, 4);
            physics_step_detail::w(state_.memory, state_.observe, site, address, 4, flags);
        }

        state_.push(mark(0xda7dau), gp()[ebx]);
        mark(0xda7dbu);
        gp()[edi] = gp()[esp] + 0xb4u;
        state_.push(mark(0xda7e2u), update ? 0xda7e7u : 0xd9897u);
        deliver(state_);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
};

} // namespace halo2::native_tu15_damage_report_delivery
