#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <array>
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_vitality_setup {

template<class State, class ObservePc, bool LiveLiteral = false>
class DamageVitalitySetup {
public:
    DamageVitalitySetup(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class ModelLookup>
    bool begin(ModelLookup lookup) {
        mark(0xda179u);
        gp()[ecx] = gp()[ebx];
        state_.push(mark(0xda17bu), image_address(0xd9230u, 0xda180u));
        lookup(state_);
        return after_model();
    }

    bool after_model() {
        mark(0xda180u);
        flags().logic(gp()[eax], 4);
        mark(0xda182u);
        if (!flags().zf) load_model_flags();

        mark(0xda1a0u);
        gp()[eax] = gp()[edi] - 1u;
        mark(0xda1a3u);
        flags().logic(gp()[eax], 4);
        store(0xda1a5u, gp()[esp] + 0x18u, 4, gp()[eax]);
        mark(0xda1a9u);
        if (flags().sf) return false;
        state_.push(mark(0xda1afu), gp()[esi]);
        mark(0xda1b0u);
        return true;
    }

    void reuse_amount() {
        mark(0xda1b2u);
        xmm()[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(gp()[esp] + 0x68u))));
        mark(0xda1b8u);
    }

    void prepare_target() {
        mark(0xda1c0u);
        gp()[ebx] = read(gp()[esp] + 0x1cu);
        mark(0xda1c4u);
        gp()[ecx] = read(gp()[esp] + 0x70u + gp()[ebx] * 4u);
        mark(0xda1c8u);
        gp()[edx] = read(image_address(0x4e78d0u, 0x4ecbd0u));
        mark(0xda1ceu);
        gp()[edx] = read(gp()[edx] + 0x44u);
        mark(0xda1d1u);
        gp()[esi] = read(image_address(0x4eb114u, 0x4f0414u));
        mark(0xda1d7u);
        gp()[eax] = gp()[ecx];
        mark(0xda1d9u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xda1deu);
        gp()[eax] *= 3u;
        mark(0xda1e1u);
        gp()[eax] = flags().shift(gp()[eax], 2, 4);
        mark(0xda1e4u);
        flags().minus(gp()[ecx], none, 4);
        mark(0xda1e7u);
        gp()[edx] = read(gp()[edx] + gp()[eax] + 8u);
        store(0xda1ebu, gp()[esp] + 0x30u, 4, gp()[eax]);
        store(0xda1efu, gp()[esp] + 0x18u, 4, gp()[edx]);
        store(0xda1f3u, gp()[esp] + 0x24u, 4, 0);
        mark(0xda1fbu);
        if (!flags().zf) load_target_damage_info();

        mark(0xda22du);
        gp()[eax] = read(gp()[edx]);
        mark(0xda22fu);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xda234u);
        gp()[eax] = flags().shift(gp()[eax], 4, 4);
        mark(0xda237u);
        gp()[ecx] = read(gp()[esi] + gp()[eax] + 8u);
        store(0xda23bu, gp()[esp] + 0x6cu, 4, gp()[ecx]);
        initialize_response();
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm() { return state_.xmm; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return LiveLiteral || state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        if constexpr (LiveLiteral) {
            state_.instruction_literal(actual);
            return actual;
        }
        const auto site = observe_pc_(actual - 0xf50u, actual);
        if (state_.services.instruction) state_.services.instruction(site);
        return site;
    }
    std::uint32_t read(std::uint32_t address) {
        return physics_step_detail::r(state_.memory, address, 4);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        const auto site = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    std::uint32_t scalar_bits() {
        return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm()[0])));
    }

    void load_model_flags() {
        mark(0xda184u);
        gp()[ecx] = read(gp()[eax]);
        mark(0xda186u);
        gp()[eax] = gp()[ecx];
        mark(0xda188u);
        gp()[eax] = flags().right(gp()[eax], 4, 4, false);
        mark(0xda18bu);
        state_.set(eax, ~state_.reg(eax, 1, 0), 1, 0);
        mark(0xda18du);
        state_.set(eax, flags().logic(state_.reg(eax, 1, 0) & 1u, 1), 1, 0);
        store(0xda18fu, gp()[esp] + 0xfu, 1, state_.reg(eax, 1, 0));

        mark(0xda193u);
        gp()[eax] = gp()[ecx];
        mark(0xda195u);
        gp()[eax] = flags().right(gp()[eax], 6, 4, false);
        mark(0xda198u);
        state_.set(eax, ~state_.reg(eax, 1, 0), 1, 0);
        mark(0xda19au);
        state_.set(eax, flags().logic(state_.reg(eax, 1, 0) & 1u, 1), 1, 0);
        store(0xda19cu, gp()[esp] + 0x12u, 1, state_.reg(eax, 1, 0));
    }

    void load_target_damage_info() {
        mark(0xda1fdu);
        gp()[eax] = read(gp()[edx]);
        mark(0xda1ffu);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xda204u);
        gp()[eax] = flags().shift(gp()[eax], 4, 4);
        mark(0xda207u);
        gp()[eax] = read(gp()[esi] + gp()[eax] + 8u);
        mark(0xda20bu);
        gp()[eax] = read(gp()[eax] + 0x38u);
        mark(0xda20eu);
        flags().minus(gp()[eax], none, 4);
        mark(0xda211u);
        if (flags().zf) return;

        mark(0xda213u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xda218u);
        gp()[eax] = flags().shift(gp()[eax], 4, 4);
        mark(0xda21bu);
        gp()[eax] = read(gp()[esi] + gp()[eax] + 8u);
        mark(0xda21fu);
        gp()[ecx] = read(gp()[eax] + 0x60u);
        mark(0xda222u);
        flags().logic(gp()[ecx], 4);
        mark(0xda224u);
        if (flags().zf || flags().sf) return;
        mark(0xda226u);
        gp()[ecx] = read(gp()[eax] + 0x64u);
        store(0xda229u, gp()[esp] + 0x24u, 4, gp()[ecx]);
    }

    void initialize_response() {
        mark(0xda23fu);
        gp()[eax] = flags().logic(0, 4);
        mark(0xda241u);
        flags().logic(gp()[ebx], 4);
        mark(0xda243u);
        gp()[ecx] = 13;
        mark(0xda248u);
        gp()[edi] = gp()[esp] + 0x34u;

        auto site = mark(0xda24cu);
        while (gp()[ecx]) {
            physics_step_detail::w(state_.memory, state_.observe, site, gp()[edi], 4, gp()[eax]);
            gp()[edi] += (state_.other_flags & 0x400u) ? 0xfffffffcu : 4u;
            --gp()[ecx];
            site = mark(0xda24cu);
        }
        store(0xda24eu, gp()[esp] + 0x4cu, 4, scalar_bits());
        mark(0xda254u);
        xmm()[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(gp()[esp] + 0x28u))));
        store(0xda25au, gp()[esp] + 0x50u, 4, scalar_bits());
        store(0xda260u, gp()[esp] + 0x3cu, 2, 0xffffu);
        mark(0xda267u);
        if (!flags().zf) return;

        const auto flags_site = mark(0xda269u);
        const auto address = gp()[esp] + 0x64u;
        const auto before = read(address);
        const auto value = flags().logic(before | 0x200u, 4);
        std::array<std::byte, 4> old_bytes{}, new_bytes{};
        for (unsigned byte = 0; byte < new_bytes.size(); ++byte) {
            old_bytes[byte] = std::byte(before >> (byte * 8u));
            new_bytes[byte] = std::byte(value >> (byte * 8u));
        }
        state_.memory.write(address, new_bytes);
        if (state_.observe) {
            state_.observe({flags_site, address, {old_bytes.begin(), old_bytes.end()},
                            {new_bytes.begin(), new_bytes.end()}});
        }
    }
};

struct ActualPc {
    std::uint32_t operator()(std::uint32_t, std::uint32_t actual) const { return actual; }
};

template<class State>
auto live_setup(State &state) {
    return DamageVitalitySetup<State, ActualPc, true>{state, {}};
}

} // namespace halo2::native_tu15_damage_vitality_setup
