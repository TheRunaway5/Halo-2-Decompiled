#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include "gameplay/units/native_tu15_damage_amount_sampler.hpp"
#include <utility>

namespace halo2::native_tu15_damage_amount {

// The paired damage provider stages a fixed or sampled authored bound, then
// blends it with the minimum amount using the request fraction and scale.
template<class State, class ObservePc, class Multiply, class Add>
class DamageAmount {
public:
    DamageAmount(State &state, ObservePc observe_pc, Multiply multiply, Add add)
        : state_(state), observe_pc_(std::move(observe_pc)),
          multiply_(std::move(multiply)), add_(std::move(add)) {}

    bool needs_sample() {
        mark(0xdc0b0u);
        xmm()[0] = scalar(gp()[ecx] + 0x10u);
        mark(0xdc0b5u);
        gp()[esp] = flags().minus(gp()[esp], 8, 4);
        mark(0xdc0b8u);
        flags().scalar_compare(xmm()[0], scalar(gp()[ecx] + 0x14u), true);
        const auto save_source = mark(0xdc0bcu);
        state_.push(save_source, gp()[esi]);
        mark(0xdc0bdu);
        gp()[esi] = gp()[eax];
        mark(0xdc0bfu);
        state_.set(eax, flags().bits() | 2u, 1, 8);
        mark(0xdc0c0u);
        flags().logic((gp()[eax] >> 8u) & 0x44u, 1);
        mark(0xdc0c3u);
        if (flags().pf) return true;
        mark(0xdc0c5u);
        return false;
    }

    void sample() { sample_bounds(state_, observe_pc_); }

    bool stage_amount() {
        const auto one = state_.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x46a0d0u : 0x465030u;
        mark(0xdc113u);
        xmm()[1] = scalar(one);
        mark(0xdc11bu);
        xmm()[1] = _mm_sub_ss(xmm()[1], scalar(gp()[esi] + 0x54u));
        mark(0xdc120u);
        xmm()[1] = multiply_(xmm()[1], scalar(gp()[ecx] + 0xcu));
        mark(0xdc125u);
        xmm()[0] = multiply_(xmm()[0], scalar(gp()[esi] + 0x54u));
        mark(0xdc12au);
        gp()[eax] = read(gp()[esi] + 0xcu);
        mark(0xdc12du);
        flags().minus(gp()[eax], 0xffffffffu, 4);
        mark(0xdc130u);
        xmm()[1] = add_(xmm()[1], xmm()[0]);
        mark(0xdc134u);
        xmm()[1] = multiply_(xmm()[1], scalar(gp()[esi] + 0x5cu));
        const auto saved_amount = mark(0xdc139u);
        physics_step_detail::w(state_.memory, state_.observe, saved_amount, gp()[esp] + 8u, 4,
                               physics_step_detail::u(_mm_cvtss_f32(xmm()[1])));
        mark(0xdc13fu);
        return flags().zf;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;
    Multiply multiply_;
    Add add_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm() { return state_.xmm; }
    std::uint32_t mark(std::uint32_t actual) {
        const auto observed = observe_pc_(actual - 0xf50u, actual);
        if (state_.services.instruction) state_.services.instruction(observed);
        return observed;
    }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory, address, 4); }
    __m128 scalar(std::uint32_t address) { return _mm_set_ss(physics_step_detail::f(read(address))); }
};

} // namespace halo2::native_tu15_damage_amount
