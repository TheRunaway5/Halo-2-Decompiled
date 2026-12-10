#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_report_dispatch {

template<class State, class ObservePc>
class DamageReportDispatch {
public:
    DamageReportDispatch(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class ConstructReport>
    void apply(ConstructReport construct_report) {
        mark(0xda7abu);
        gp()[eax] = read(gp()[esp] + 0x1cu);
        mark(0xda7afu);
        gp()[ebx] = read(gp()[esp] + gp()[eax] * 4u + 0x70u);
        state_.push(mark(0xda7b3u), gp()[ebx]);

        mark(0xda7b4u);
        gp()[eax] = gp()[esp] + 0xb4u;
        mark(0xda7bbu);
        gp()[edi] = gp()[esp] + 0x38u;
        mark(0xda7bfu);
        gp()[esi] = gp()[ebp];
        const auto resume = native_tu15_damage_tail_observation::title_update(state_, observe_pc_) ? 0xda7c6u : 0xd9876u;
        state_.push(mark(0xda7c1u), resume);
        construct_report(state_);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory, address, 4); }
};

} // namespace halo2::native_tu15_damage_report_dispatch
