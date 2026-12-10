#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_engine_amount {

template<class State, class ObservePc, class Multiply>
class DamageEngineAmount {
public:
    DamageEngineAmount(State &state, ObservePc observe_pc, Multiply multiply)
        : state_(state), observe_pc_(std::move(observe_pc)), multiply_(std::move(multiply)) {}

    template<class VictimPlayer, class PlayerScale, class Relationship, class Difficulty>
    void finish(VictimPlayer victim_player, PlayerScale player_scale, Relationship relationship,
                Difficulty difficulty) {
        mark(0xdc1e7u);
        gp()[ecx] = read(image_address(0x4f10b8u, 0x4f63b8u));
        mark(0xdc1edu);
        gp()[edx] = read(gp()[ecx] + 0xc14u);
        mark(0xdc1f3u);
        gp()[eax] = read(image_address(0x566084u, 0x56dfa0u) + gp()[edx] * 4u);
        mark(0xdc1fau);
        flags().logic(gp()[eax], 4);
        mark(0xdc1fcu);
        if (!flags().zf) {
            finish_engine(victim_player, player_scale);
            return;
        }
        finish_campaign(relationship, difficulty);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;
    Multiply multiply_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm() { return state_.xmm; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        const auto site = observe_pc_(actual - 0xf50u, actual);
        if (state_.services.instruction) state_.services.instruction(site);
        return site;
    }
    std::uint32_t read(std::uint32_t address, unsigned size = 4) {
        return physics_step_detail::r(state_.memory, address, size);
    }
    __m128 load_scalar(std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(address))));
    }
    void write_byte(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        const auto site = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 1, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) { state_.push(mark(pc), value); }

    template<class Provider>
    void call(std::uint32_t pc, std::uint32_t return_pc, Provider &provider) {
        push(pc, image_address(return_pc - 0xf50u, return_pc));
        provider(state_);
    }

    void return_amount(std::uint32_t restore, std::uint32_t adjust, std::uint32_t ret) {
        mark(restore);
        gp()[esi] = state_.pop();
        mark(adjust);
        gp()[esp] = flags().plus(gp()[esp], 8, 4);
        mark(ret);
        state_.pop();
        gp()[esp] += 4u;
    }

    template<class VictimPlayer, class PlayerScale>
    void finish_engine(VictimPlayer &victim_player, PlayerScale &player_scale) {
        mark(0xdc1feu);
        gp()[eax] = gp()[ebx];
        call(0xdc200u, 0xdc205u, victim_player);
        mark(0xdc205u);
        gp()[ecx] = read(gp()[esi] + 8u);
        call(0xdc208u, 0xdc20du, player_scale);
        mark(0xdc20du);
        xmm()[1] = xmm()[0];
        mark(0xdc210u);
        flags().scalar_compare(xmm()[1], load_scalar(image_address(0x465048u, 0x46a0e8u)), true);
        mark(0xdc217u);
        xmm()[0] = multiply_(xmm()[0], load_scalar(gp()[esp] + 8u));
        mark(0xdc21du);
        state_.set(eax, flags().bits() | 2u, 1, 8);
        mark(0xdc21eu);
        flags().logic(state_.reg(eax, 1, 8) & 0x44u, 1);
        mark(0xdc221u);
        if (flags().pf) {
            return_amount(0xdc2a2u, 0xdc2a3u, 0xdc2a6u);
            return;
        }
        write_byte(0xdc223u, gp()[esi] + 0x68u, 0);
        return_amount(0xdc227u, 0xdc228u, 0xdc22bu);
    }

    template<class Relationship, class Difficulty>
    void finish_campaign(Relationship &relationship, Difficulty &difficulty) {
        mark(0xdc22eu);
        state_.set(esi, read(gp()[esi] + 0x10u, 2), 2, 0);
        const auto designator = std::uint16_t(gp()[esi]);
        mark(0xdc232u);
        flags().minus(designator, 0xffffffffu, 2);
        mark(0xdc236u);
        if (flags().zf) {
            return_unmodified();
            return;
        }
        mark(0xdc238u);
        gp()[eax] = read(image_address(0x4edf18u, 0x4f3218u));
        mark(0xdc23du);
        flags().minus(read(gp()[eax] + 8u), 1, 4);
        mark(0xdc241u);
        if (!flags().zf) {
            return_unmodified();
            return;
        }

        mark(0xdc243u);
        flags().logic(designator, 2);
        mark(0xdc246u);
        if (std::bit_cast<std::int16_t>(designator) >= 0) {
            mark(0xdc248u);
            flags().minus(designator, 16, 2);
            mark(0xdc24cu);
            if (designator < 16 && relationship_allows(relationship)) {
                mark(0xdc29cu);
                xmm()[0] = load_scalar(gp()[esp] + 8u);
                return_amount(0xdc2a2u, 0xdc2a3u, 0xdc2a6u);
                return;
            }
        }

        push(0xdc279u, 0);
        call(0xdc27bu, 0xdc280u, difficulty);
        mark(0xdc280u);
        gp()[edx] = read(gp()[esp] + 0x10u);
        mark(0xdc284u);
        xmm()[0] = multiply_(xmm()[0], xmm()[1]);
        write_byte(0xdc288u, gp()[edx], 1);
        return_amount(0xdc28bu, 0xdc28cu, 0xdc28fu);
    }

    void return_unmodified() {
        mark(0xdc292u);
        xmm()[0] = xmm()[1];
        return_amount(0xdc295u, 0xdc296u, 0xdc299u);
    }

    template<class Relationship>
    bool relationship_allows(Relationship &relationship) {
        mark(0xdc24eu);
        gp()[ecx] = read(image_address(0x4fcdc4u, 0x5020c4u));
        mark(0xdc254u);
        gp()[edx] = std::uint16_t(gp()[esi]);
        mark(0xdc257u);
        gp()[edx] = flags().shift(gp()[edx], 4, 4);
        mark(0xdc25au);
        gp()[ecx] = flags().plus(gp()[ecx], 0xc4u, 4);
        mark(0xdc260u);
        gp()[edx] = flags().increment(gp()[edx], 4, false);
        push(0xdc261u, gp()[ecx]);
        call(0xdc262u, 0xdc267u, relationship);

        mark(0xdc267u);
        state_.set(eax, flags().minus(0, state_.reg(eax, 1, 0), 1), 1, 0);
        mark(0xdc269u);
        const auto result = state_.reg(eax, 1, 0);
        state_.set(eax, flags().borrow(result, result, 1), 1, 0);
        mark(0xdc26bu);
        state_.set(eax, flags().increment(state_.reg(eax, 1, 0), 1, false), 1, 0);
        write_byte(0xdc26du, gp()[esp] + 7u, state_.reg(eax, 1, 0));
        mark(0xdc271u);
        if (flags().zf) return true;
        mark(0xdc273u);
        xmm()[1] = load_scalar(gp()[esp] + 8u);
        return false;
    }
};

} // namespace halo2::native_tu15_damage_engine_amount
