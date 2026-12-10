#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_vitality_dispatch {

template<class State, class ObservePc>
class DamageVitalityDispatch {
public:
    DamageVitalityDispatch(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Vitality, class Passengers>
    void apply(Vitality vitality, Passengers passengers) {
        if (admits_vitality()) apply_vitality(vitality);
        if (admits_passengers()) apply_passengers(passengers);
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
    void mark(std::uint32_t actual) {
        native_tu15_damage_tail_observation::instruction(state_, observe_pc_, actual);
    }
    void push(std::uint32_t actual, std::uint32_t value) {
        const auto site = native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
        state_.push(site, value);
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    __m128 scalar(std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(address))));
    }

    bool admits_vitality() {
        mark(0xda5d7u);
        flags().logic(read(gp()[ebp] + 4u, 1) & 0x20u, 1);
        mark(0xda5dbu);
        if (!flags().zf) return false;

        mark(0xda5ddu);
        gp()[ecx] = read(gp()[esp] + 0x20u);
        mark(0xda5e1u);
        gp()[eax] = read(gp()[ecx] + 4u);
        mark(0xda5e4u);
        flags().logic(state_.reg(eax, 1, 8) & 2u, 1);
        mark(0xda5e7u);
        if (!flags().zf) return false;

        mark(0xda5e9u);
        state_.set(eax, read(gp()[esp] + 0x17u, 1), 1, 0);
        mark(0xda5edu);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda5efu);
        if (!flags().zf) {
            mark(0xda5f1u);
            state_.set(eax, read(gp()[ebp] + 0x68u, 1), 1, 0);
            mark(0xda5f4u);
            flags().logic(state_.reg(eax, 1, 0), 1);
            mark(0xda5f6u);
            if (flags().zf) return false;
        }

        mark(0xda5f8u);
        gp()[edx] = read(gp()[esp] + 0x18u);
        mark(0xda5fcu);
        state_.xmm[0] = scalar(gp()[edx] + 0xe8u);
        mark(0xda604u);
        flags().scalar_compare(state_.xmm[0], scalar(image_address(0x465048u, 0x46a0e8u)), false);
        mark(0xda60bu);
        if (flags().cf || flags().zf) return false;

        mark(0xda60du);
        flags().logic(gp()[edi], 4);
        mark(0xda60fu);
        if (flags().zf) return true;

        mark(0xda611u);
        state_.set(eax, read(gp()[esp] + 0x16u, 1), 1, 0);
        mark(0xda615u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda617u);
        if (flags().zf) return false;

        mark(0xda619u);
        flags().logic(read(gp()[esi], 1) & 1u, 1);
        mark(0xda61cu);
        return !flags().zf;
    }

    template<class Vitality>
    void apply_vitality(Vitality &vitality) {
        mark(0xda61eu);
        gp()[ecx] = read(gp()[esp] + 0x20u);
        mark(0xda622u);
        gp()[eax] = gp()[esp] + 0x34u;
        push(0xda626u, gp()[eax]);
        mark(0xda627u);
        gp()[eax] = read(gp()[esp] + gp()[edi] * 4u + 0x74u);
        push(0xda62bu, gp()[ebp]);
        push(0xda62cu, gp()[ecx]);
        push(0xda62du, gp()[eax]);
        push(0xda62eu, image_address(0xd96e3u, 0xda633u));
        vitality(state_);
    }

    bool admits_passengers() {
        mark(0xda633u);
        gp()[edx] = read(image_address(0x4edf18u, 0x4f3218u));
        mark(0xda639u);
        flags().minus(read(gp()[edx] + 0xcu, 1), 4, 1);
        mark(0xda63du);
        if (flags().zf) return false;

        mark(0xda63fu);
        gp()[eax] = read(image_address(0x4e78d0u, 0x4ecbd0u));
        mark(0xda644u);
        gp()[ecx] = read(gp()[eax] + 0x44u);
        mark(0xda647u);
        gp()[eax] = read(gp()[esp] + 0x30u);
        mark(0xda64bu);
        state_.set(ecx, read(gp()[ecx] + gp()[eax] + 3u, 1), 1, 0);
        mark(0xda64fu);
        gp()[edx] = 1;
        mark(0xda654u);
        gp()[edx] = flags().shift(gp()[edx], state_.reg(ecx, 1, 0), 4);
        mark(0xda656u);
        flags().logic(state_.reg(edx, 1, 0) & 2u, 1);
        mark(0xda659u);
        if (flags().zf) return false;

        mark(0xda65bu);
        flags().logic(gp()[edi], 4);
        mark(0xda65du);
        if (!flags().zf) return false;

        mark(0xda65fu);
        gp()[eax] = read(gp()[esp] + 0x38u);
        mark(0xda663u);
        flags().logic(gp()[eax], 4);
        mark(0xda665u);
        if (flags().zf) return false;

        mark(0xda667u);
        gp()[eax] = read(gp()[ebp] + 4u);
        mark(0xda66au);
        flags().logic(state_.reg(eax, 1, 8) & 0x10u, 1);
        mark(0xda66du);
        if (flags().zf) return true;

        mark(0xda66fu);
        gp()[eax] = read(gp()[esi]);
        mark(0xda671u);
        flags().logic(state_.reg(eax, 1, 8) & 1u, 1);
        mark(0xda674u);
        return !flags().zf;
    }

    template<class Passengers>
    void apply_passengers(Passengers &passengers) {
        mark(0xda676u);
        gp()[eax] = read(gp()[esp] + gp()[edi] * 4u + 0x70u);
        push(0xda67au, gp()[eax]);
        push(0xda67bu, gp()[ebp]);
        push(0xda67cu, image_address(0xd9731u, 0xda681u));
        passengers(state_);
    }
};

} // namespace halo2::native_tu15_damage_vitality_dispatch
