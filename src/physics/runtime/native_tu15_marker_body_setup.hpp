#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_tu15_marker_body_setup {

template<class State>
class BodySetup {
public:
    explicit BodySetup(State &state) : state_(state) {}

    // The two original exits enter the body-weight loop or bypass it.
    template<class RandomRange>
    bool skip_body_weights(RandomRange random_range) {
        prepare_ranges(random_range);
        return prepare_centers();
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;

    void at(std::uint32_t pc) { state_.instruction_literal(pc); }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return physics_step_detail::r(state_.memory, address, 4);
    }

    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t data) {
        at(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, address, 4, data);
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        state_.push(pc, value);
    }

    template<class RandomRange>
    void prepare_ranges(RandomRange &random_range) {
        auto &gp = state_.gp;
        gp[edx] = read(0xe371cu, gp[ebx]);
        gp[eax] = read(0xe371eu, 0x4f0414u);
        gp[esi] = read(0xe3723u, 0x4f3cd8u);
        at(0xe3729u);
        gp[edx] = state_.flags.logic(gp[edx] & 0xffffu, 4);
        at(0xe372fu);
        gp[edx] = state_.flags.shift(gp[edx], 4, 4);
        gp[ecx] = read(0xe3732u, gp[eax] + gp[edx] + 8u);

        push(0xe3736u, 0x40500000u);
        write(0xe373bu, gp[esp] + 0x20u, gp[ecx]);
        push(0xe373fu, 0x3fc00000u);
        at(0xe3744u);
        gp[ecx] = gp[esi];
        push(0xe3746u, 0xe374bu);
        random_range(state_);
        at(0xe374bu);
        native_two_bone_solve::x87::store_pop(state_, 0xe374bu, gp[esp] + 0x20u);

        push(0xe374fu, 0x3fc00000u);
        push(0xe3754u, 0x3f400000u);
        at(0xe3759u);
        gp[ecx] = gp[esi];
        push(0xe375bu, 0xe3760u);
        random_range(state_);
        at(0xe3760u);
        native_two_bone_solve::x87::store_pop(state_, 0xe3760u, gp[esp] + 0x28u);
    }

    bool prepare_centers() {
        using physics_step_detail::f;
        using physics_step_detail::u;
        auto &gp = state_.gp;
        auto &xmm = state_.xmm;
        const auto stack = gp[esp];

        gp[edx] = read(0xe3764u, 0x474ce8u);
        gp[eax] = read(0xe376au, gp[edx]);
        gp[ecx] = read(0xe376cu, gp[edx] + 4u);
        gp[edx] = read(0xe376fu, gp[edx] + 8u);
        at(0xe3772u);
        xmm[3] = _mm_setzero_ps();
        write(0xe3775u, stack + 0x2cu, gp[eax]);
        xmm[6] = _mm_set_ss(f(read(0xe3779u, stack + 0x2cu)));
        at(0xe377fu);
        gp[eax] = gp[ebp] * 3u;
        gp[ebp] = read(0xe3783u, gp[edi] + 0x74u);
        at(0xe3786u);
        gp[eax] = state_.flags.shift(gp[eax], 5, 4);
        write(0xe3789u, stack + 0x30u, gp[ecx]);
        gp[ecx] = read(0xe378du, gp[edi] + 0x70u);
        xmm[5] = _mm_set_ss(f(read(0xe3790u, stack + 0x30u)));
        write(0xe3796u, stack + 0x34u, gp[edx]);
        gp[edx] = read(0xe379au, gp[ecx] + gp[eax] + 0x40u);
        gp[eax] = read(0xe379eu, gp[edx] + 0x3cu);
        xmm[1] = _mm_set_ss(f(read(0xe37a1u, gp[eax] + 0x70u)));
        xmm[2] = _mm_set_ss(f(read(0xe37a6u, gp[eax] + 0x74u)));
        xmm[7] = _mm_set_ss(f(read(0xe37abu, gp[eax] + 0x78u)));
        xmm[4] = _mm_set_ss(f(read(0xe37b0u, stack + 0x34u)));
        at(0xe37b6u);
        gp[eax] = state_.flags.plus(gp[eax], 0x70u, 4);
        at(0xe37b9u);
        gp[esi] = state_.flags.logic(0, 4);
        at(0xe37bbu);
        state_.flags.logic(gp[ebp], 4);
        write(0xe37bdu, stack + 0x14u, u(_mm_cvtss_f32(xmm[3])));
        write(0xe37c3u, stack + 0x44u, u(_mm_cvtss_f32(xmm[1])));
        write(0xe37c9u, stack + 0x48u, u(_mm_cvtss_f32(xmm[2])));
        write(0xe37cfu, stack + 0x4cu, u(_mm_cvtss_f32(xmm[7])));
        at(0xe37d5u);
        if (state_.flags.zf || state_.flags.sf != state_.flags.of) return true;

        at(0xe37d7u);
        gp[ecx] = state_.flags.plus(gp[ecx], 0x40u, 4);
        write(0xe37dau, stack + 0x18u, gp[ecx]);
        at(0xe37deu);
        return false;
    }
};

} // namespace halo2::native_tu15_marker_body_setup
