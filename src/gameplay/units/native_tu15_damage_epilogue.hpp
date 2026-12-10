#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include <cstdint>
#include <utility>

namespace halo2::native_tu15_damage_epilogue {

template<class State, class ObservePc>
class DamageEpilogue {
public:
    DamageEpilogue(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    std::uint32_t finish() {
        auto &regs = state_.gp;
        mark(0xda81cu);
        regs[edi] = state_.pop();
        mark(0xda81du);
        regs[ebp] = state_.pop();
        mark(0xda81eu);
        regs[ebx] = state_.pop();
        mark(0xda81fu);
        regs[esp] = state_.flags.plus(regs[esp], 0xf4u, 4);
        mark(0xda825u);
        const auto return_address = state_.pop();
        regs[esp] += 0x18u;
        return return_address;
    }

private:
    enum Register { ebx = 3, esp = 4, ebp = 5, edi = 7 };
    State &state_;
    ObservePc observe_pc_;

    void mark(std::uint32_t actual) {
        native_tu15_damage_tail_observation::instruction(state_, observe_pc_, actual);
    }
};

} // namespace halo2::native_tu15_damage_epilogue
