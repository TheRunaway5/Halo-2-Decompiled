#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_report_impulse {

template<class State, class ObservePc, class Multiply, class Add>
class DamageReportImpulse {
public:
    DamageReportImpulse(State &state, ObservePc observe_pc, Multiply multiply, Add add)
        : state_(state), observe_pc_(std::move(observe_pc)), multiply_(multiply), add_(add) {}

    template<class Normalize>
    void prepare_second_direction(Normalize normalize) {
        const bool update = state_.image == SourcePhysicsContactImage::TitleUpdate15;
        const auto stack = state_.gp[esp];
        auto &vectors = state_.xmm;
        mark(0xdbea1u);
        vectors[1] = load(stack + 0x10u);
        save_scaled_component(0xdbea7u, 0xdbeadu, 0xdbeb1u, stack + 0x18u, stack + 0x30u);
        save_scaled_component(0xdbeb7u, 0xdbebdu, 0xdbec1u, stack + 0x1cu, stack + 0x34u);

        mark(0xdbec7u);
        vectors[0] = load(stack + 0x20u);
        mark(0xdbecdu);
        vectors[2] = vectors[0];
        mark(0xdbed0u);
        vectors[0] = add_(vectors[0], load(update ? 0x456918u : 0x452000u));
        mark(0xdbed8u);
        vectors[2] = multiply_(vectors[2], vectors[1]);
        mark(0xdbedcu);
        state_.gp[eax] = stack + 0x18u;
        store(0xdbee0u, stack + 0x38u, vectors[2]);
        store(0xdbee6u, stack + 0x20u, vectors[0]);
        state_.push(mark(0xdbeecu), update ? 0xdbef1u : 0xdafa1u);
        normalize(state_);
    }

private:
    enum Register { eax = 0, esp = 4 };
    State &state_;
    ObservePc observe_pc_;
    Multiply multiply_;
    Add add_;

    std::uint32_t mark(std::uint32_t actual) {
        const auto site = observe_pc_(actual - 0xf50u, actual);
        if (state_.services.instruction) state_.services.instruction(site);
        return site;
    }
    __m128 load(std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(physics_step_detail::r(state_.memory, address, 4)));
    }
    void store(std::uint32_t pc, std::uint32_t address, __m128 value) {
        const auto site = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4,
                               physics_step_detail::u(_mm_cvtss_f32(value)));
    }
    void save_scaled_component(std::uint32_t load_pc, std::uint32_t multiply_pc, std::uint32_t store_pc,
                               std::uint32_t source, std::uint32_t destination) {
        auto &vectors = state_.xmm;
        mark(load_pc);
        vectors[0] = load(source);
        mark(multiply_pc);
        vectors[0] = multiply_(vectors[0], vectors[1]);
        store(store_pc, destination, vectors[0]);
    }
};

} // namespace halo2::native_tu15_damage_report_impulse
