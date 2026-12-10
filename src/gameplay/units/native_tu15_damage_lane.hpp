#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_lane {

template<class State, class ObservePc, bool LiveLiteral = false>
class DamageLane {
public:
    DamageLane(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Counter>
    bool admits_vitality(Counter counter) {
        record_player_event(counter);
        if (!load_model()) return false;
        select_part_lane();
        select_material();
        stage_collision_fields();
        select_section();
        stage_shield_material();
        return has_effect();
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
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    __m128 scalar(std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(address))));
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        const auto site = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        state_.push(mark(pc), value);
    }
    static std::uint32_t signed_word(std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    template<class Counter>
    void record_player_event(Counter &counter) {
        mark(0xda271u);
        state_.set(eax, read(gp()[ebp] + 0x7eu, 2), 2, 0);
        mark(0xda275u);
        flags().minus(state_.reg(eax, 2, 0), 0xffffu, 2);
        mark(0xda279u);
        if (flags().zf) return;

        mark(0xda27bu);
        gp()[edi] = read(gp()[ebp] + 8u);
        mark(0xda27eu);
        flags().minus(gp()[edi], none, 4);
        mark(0xda281u);
        if (flags().zf) return;

        mark(0xda283u);
        state_.set(ecx, read(gp()[edx] + 0xaau, 1), 1, 0);
        mark(0xda289u);
        gp()[ebx] = 1;
        mark(0xda28eu);
        gp()[ebx] = flags().shift(gp()[ebx], state_.reg(ecx, 1, 0), 4);
        mark(0xda290u);
        flags().logic(state_.reg(ebx, 1, 0) & 3u, 1);
        mark(0xda293u);
        if (flags().zf) return;

        mark(0xda295u);
        gp()[edx] = read(gp()[edx] + 0x13cu);
        mark(0xda29bu);
        flags().minus(gp()[edx], none, 4);
        mark(0xda29eu);
        if (flags().zf) return;

        push(0xda2a0u, gp()[eax]);
        push(0xda2a1u, gp()[edi]);
        mark(0xda2a2u);
        gp()[eax] = gp()[edx];
        push(0xda2a4u, image_address(0xd9359u, 0xda2a9u));
        counter(state_);
        mark(0xda2a9u);
        gp()[esi] = read(image_address(0x4eb114u, 0x4f0414u));
        store(0xda2afu, gp()[ebp] + 0x7eu, 2, 0xffffu);
    }

    bool load_model() {
        mark(0xda2b5u);
        gp()[eax] = read(gp()[esp] + 0x24u);
        mark(0xda2b9u);
        flags().logic(gp()[eax], 4);
        mark(0xda2bbu);
        if (flags().zf) return false;

        mark(0xda2c1u);
        gp()[edx] = read(gp()[esp] + 0x6cu);
        mark(0xda2c5u);
        gp()[eax] = read(gp()[edx] + 0x38u);
        mark(0xda2c8u);
        flags().minus(gp()[eax], none, 4);
        mark(0xda2cbu);
        if (flags().zf) return false;

        mark(0xda2d1u);
        gp()[edx] = read(gp()[esp] + 0x24u);
        mark(0xda2d5u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xda2dau);
        gp()[eax] = flags().shift(gp()[eax], 4, 4);
        mark(0xda2ddu);
        gp()[eax] = read(gp()[eax] + gp()[esi] + 8u);
        return true;
    }

    void select_part_lane() {
        mark(0xda2e1u);
        state_.set(esi, read(gp()[esp] + 0x110u, 2), 2, 0);
        mark(0xda2e9u);
        state_.set(ebx, flags().logic(0, 1), 1, 0);
        mark(0xda2ebu);
        flags().logic(state_.reg(esi, 2, 0), 2);
        store(0xda2eeu, gp()[esp] + 0x17u, 1, state_.reg(ebx, 1, 0));
        store(0xda2f2u, gp()[esp] + 0x38u, 4, gp()[edx]);
        mark(0xda2f6u);
        if (flags().sf) return;
        mark(0xda2f8u);
        gp()[edi] = read(gp()[edx] + 0xc4u);
        mark(0xda2feu);
        gp()[ecx] = signed_word(gp()[esi]);
        mark(0xda301u);
        flags().minus(gp()[ecx], gp()[edi], 4);
        mark(0xda303u);
        if (flags().sf == flags().of) return;

        mark(0xda305u);
        gp()[edi] = read(gp()[edx] + 0xc8u);
        mark(0xda30bu);
        gp()[ecx] = flags().shift(gp()[ecx], 4, 4);
        mark(0xda30eu);
        state_.set(ecx, read(gp()[ecx] + gp()[edi], 2), 2, 0);
        store(0xda312u, gp()[esp] + 0x3cu, 2, state_.reg(ecx, 2, 0));
    }

    void select_material() {
        mark(0xda317u);
        gp()[edi] = read(gp()[esp] + 0x1cu);
        mark(0xda31bu);
        gp()[ecx] = read(gp()[esp] + gp()[edi] * 4u + 0x70u);
        mark(0xda31fu);
        flags().minus(gp()[ecx], read(gp()[esp] + 0x10cu), 4);
        mark(0xda326u);
        if (flags().zf) {
            mark(0xda328u);
            state_.set(ecx, read(gp()[esp] + 0x118u, 2), 2, 0);
            mark(0xda330u);
            flags().minus(state_.reg(ecx, 2, 0), 0xffffu, 2);
            mark(0xda334u);
            if (!flags().zf) {
                select_collision_material();
                return;
            }
        } else {
            mark(0xda350u);
            flags().logic(read(gp()[ebp] + 4u, 1) & 1u, 1);
            mark(0xda354u);
            if (flags().zf) return;
        }
        mark(0xda356u);
        state_.set(eax, read(gp()[edx] + 0xceu, 2), 2, 0);
        store(0xda35du, gp()[ebp] + 0x7cu, 2, state_.reg(eax, 2, 0));
    }

    void select_collision_material() {
        mark(0xda336u);
        gp()[eax] = read(gp()[eax] + 0x5cu);
        mark(0xda339u);
        gp()[ecx] = signed_word(gp()[ecx]);
        mark(0xda33cu);
        gp()[ecx] *= 5;
        mark(0xda33fu);
        gp()[eax] += gp()[ecx] * 4u;
        mark(0xda342u);
        state_.set(ecx, read(gp()[eax] + 0x10u, 2), 2, 0);
        store(0xda346u, gp()[ebp] + 0x7cu, 2, state_.reg(ecx, 2, 0));
        store(0xda34au, gp()[esp] + 0x34u, 4, gp()[eax]);
        mark(0xda34eu);
    }

    void stage_collision_fields() {
        mark(0xda361u);
        flags().logic(gp()[edi], 4);
        mark(0xda363u);
        if (flags().zf) {
            mark(0xda365u);
            gp()[ecx] = signed_word(read(gp()[esp] + 0x114u, 2));
            store(0xda36du, gp()[esp] + 0x40u, 4, gp()[ecx]);
            mark(0xda371u);
            gp()[ecx] = read(gp()[esp] + 0x11cu);
            mark(0xda378u);
            gp()[eax] = signed_word(gp()[esi]);
            store(0xda37bu, gp()[esp] + 0x48u, 4, gp()[ecx]);
            mark(0xda37fu);
        } else {
            mark(0xda381u);
            gp()[eax] = flags().logic(none, 4);
            store(0xda384u, gp()[esp] + 0x40u, 4, gp()[eax]);
            store(0xda388u, gp()[esp] + 0x48u, 4, 0);
        }
        store(0xda390u, gp()[esp] + 0x44u, 4, gp()[eax]);
    }

    void select_section() {
        mark(0xda394u);
        gp()[eax] = read(gp()[esp] + 0x34u);
        mark(0xda398u);
        flags().logic(gp()[eax], 4);
        mark(0xda39au);
        if (flags().zf) {
            mark(0xda3a2u);
            state_.set(eax, read(gp()[edx] + 8u, 2), 2, 0);
        } else {
            mark(0xda39cu);
            state_.set(eax, read(gp()[eax] + 6u, 2), 2, 0);
            mark(0xda3a0u);
        }
        mark(0xda3a6u);
        gp()[eax] = signed_word(gp()[eax]);
        mark(0xda3a9u);
        flags().logic(gp()[eax], 4);
        mark(0xda3abu);
        if (flags().sf) return;
        mark(0xda3adu);
        flags().minus(gp()[eax], read(gp()[edx] + 0xbcu), 4);
        mark(0xda3b3u);
        if (flags().sf == flags().of) return;

        mark(0xda3b5u);
        gp()[ecx] = read(gp()[edx] + 0xc0u);
        mark(0xda3bbu);
        gp()[eax] = flags().product(gp()[eax], 0x38u);
        mark(0xda3beu);
        flags().logic(read(gp()[ecx] + gp()[eax] + 4u) & 0x100u, 4);
        mark(0xda3c6u);
        if (flags().zf) return;
        mark(0xda3c8u);
        state_.set(ebx, 1, 1, 0);
        store(0xda3cau, gp()[esp] + 0x17u, 1, state_.reg(ebx, 1, 0));
    }

    void stage_shield_material() {
        mark(0xda3ceu);
        xmm()[0] = _mm_setzero_ps();
        mark(0xda3d1u);
        xmm()[1] = scalar(gp()[esp] + 0x28u);
        mark(0xda3d7u);
        flags().scalar_compare(xmm()[1], xmm()[0], true);
        mark(0xda3dau);
        state_.set(eax, flags().bits() | 2u, 1, 8);
        mark(0xda3dbu);
        flags().logic(state_.reg(eax, 1, 8) & 0x44u, 1);
        mark(0xda3deu);
        if (flags().pf) return;
        mark(0xda3e0u);
        flags().logic(gp()[edi], 4);
        mark(0xda3e2u);
        if (!flags().zf) return;

        mark(0xda3e4u);
        gp()[eax] = read(gp()[esp] + 0x18u);
        mark(0xda3e8u);
        xmm()[2] = scalar(gp()[eax] + 0xf0u);
        mark(0xda3f0u);
        flags().scalar_compare(xmm()[2], xmm()[0], false);
        mark(0xda3f3u);
        if (flags().cf || flags().zf) return;
        mark(0xda3f5u);
        flags().logic(state_.reg(ebx, 1, 0), 1);
        mark(0xda3f7u);
        if (!flags().zf) return;

        mark(0xda3f9u);
        state_.set(edx, read(gp()[edx] + 0xccu, 2), 2, 0);
        store(0xda400u, gp()[ebp] + 0x7cu, 2, state_.reg(edx, 2, 0));
        mark(0xda404u);
        gp()[eax] = read(gp()[eax] + 0xf0u);
        store(0xda40au, gp()[ebp] + 0x78u, 4, gp()[eax]);
    }

    bool has_effect() {
        mark(0xda40du);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        mark(0xda410u);
        if (!flags().cf && !flags().zf) return true;
        mark(0xda412u);
        state_.set(eax, read(gp()[ebp] + 0x68u, 1), 1, 0);
        mark(0xda415u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda417u);
        if (!flags().zf) return true;

        mark(0xda419u);
        xmm()[1] = scalar(gp()[ebp] + 0x58u);
        mark(0xda41eu);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        mark(0xda421u);
        return !flags().cf && !flags().zf;
    }
};

template<class State>
auto live_lane(State &state) {
    auto original_pc = [](std::uint32_t, std::uint32_t actual) { return actual; };
    return DamageLane<State, decltype(original_pc), true>{state, original_pc};
}

} // namespace halo2::native_tu15_damage_lane
