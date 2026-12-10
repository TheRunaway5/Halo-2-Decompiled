#pragma once

#include "gameplay/units/native_tu15_damage_tail_observation.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <utility>

namespace halo2::native_tu15_damage_reporting_setup {

template<class State, class ObservePc>
class DamageReportingSetup {
public:
    DamageReportingSetup(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class MarkDamaged>
    void apply(MarkDamaged mark_damaged) {
        if (!needs_report()) return;
        if (reports_shield()) write_shield_report();
        else write_body_report();

        mark(0xda769u);
        gp()[eax] = read(gp()[esp] + gp()[edi] * 4u + 0x70u);
        const auto call_site = mark(0xda76du);
        state_.push(call_site, image_address(0xd9822u, 0xda772u));
        mark_damaged(state_);
        write(0xda772u, gp()[esp] + 0x15u, 1, 1);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm() { return state_.xmm; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return native_tu15_damage_tail_observation::title_update(state_, observe_pc_) ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        return native_tu15_damage_tail_observation::site(state_, observe_pc_, actual);
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    void write(std::uint32_t actual, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state_.memory, state_.observe, mark(actual), address, width, value);
    }
    __m128 scalar(std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(address))));
    }
    bool above() { return !flags().cf && !flags().zf; }

    bool needs_report() {
        mark(0xda6ddu);
        state_.set(eax, read(gp()[esp] + 0x15u, 1), 1, 0);
        mark(0xda6e1u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda6e3u);
        if (!flags().zf) return false;

        mark(0xda6e9u);
        xmm()[3] = scalar(gp()[esp] + 0x54u);
        mark(0xda6efu);
        xmm()[0] = scalar(image_address(0x46504cu, 0x46a0ecu));
        mark(0xda6f7u);
        flags().scalar_compare(xmm()[3], xmm()[0], false);
        mark(0xda6fau);
        xmm()[1] = scalar(gp()[esp] + 0x5cu);
        mark(0xda700u);
        xmm()[2] = scalar(gp()[esp] + 0x58u);
        mark(0xda706u);
        if (above()) return true;

        mark(0xda708u);
        flags().scalar_compare(xmm()[2], xmm()[0], false);
        mark(0xda70bu);
        if (above()) return true;

        mark(0xda70du);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        mark(0xda710u);
        return above();
    }

    bool reports_shield() {
        mark(0xda712u);
        flags().scalar_compare(xmm()[1], xmm()[2], false);
        mark(0xda715u);
        xmm()[0] = xmm()[1];
        mark(0xda718u);
        if (!above()) {
            mark(0xda71au);
            xmm()[0] = xmm()[2];
        }
        mark(0xda71du);
        flags().scalar_compare(xmm()[3], xmm()[0], false);
        mark(0xda720u);
        gp()[eax] = read(gp()[esp] + 0x18u);
        mark(0xda724u);
        return above();
    }

    void write_shield_report() {
        mark(0xda726u);
        gp()[ecx] = read(gp()[esp] + 0x38u);
        mark(0xda72au);
        state_.set(edx, read(gp()[ecx] + 0xccu, 2), 2, 0);
        write(0xda731u, gp()[ebp] + 0x7cu, 2, state_.reg(edx, 2, 0));
        mark(0xda735u);
        gp()[ecx] = read(gp()[eax] + 0xf0u);
        write(0xda73bu, gp()[ebp] + 0x78u, 4, gp()[ecx]);
        mark(0xda73eu);
    }

    void write_body_report() {
        mark(0xda740u);
        xmm()[0] = _mm_xor_ps(xmm()[0], xmm()[0]);
        mark(0xda743u);
        flags().scalar_compare(xmm()[0], scalar(gp()[eax] + 0xecu), false);
        mark(0xda74au);
        if (!above()) {
            mark(0xda74cu);
            xmm()[1] = scalar(gp()[eax] + 0xecu);
            mark(0xda754u);
            xmm()[0] = scalar(image_address(0x465030u, 0x46a0d0u));
            mark(0xda75cu);
            flags().scalar_compare(xmm()[1], xmm()[0], false);
            mark(0xda75fu);
            if (!above()) {
                mark(0xda761u);
                xmm()[0] = xmm()[1];
            }
        }
        write(0xda764u, gp()[ebp] + 0x78u, 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm()[0])));
    }
};

} // namespace halo2::native_tu15_damage_reporting_setup
