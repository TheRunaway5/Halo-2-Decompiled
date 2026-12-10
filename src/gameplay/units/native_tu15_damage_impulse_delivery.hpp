#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_damage_impulse_delivery {

template<class State, class ObservePc, class Multiply>
class DamageImpulseDispatch {
public:
    DamageImpulseDispatch(State &state, ObservePc observe_pc, Multiply multiply)
        : state_(state), observe_pc_(std::move(observe_pc)), multiply_(multiply) {}

    std::uint32_t target() {
        auto &regs = state_.gp;
        const auto stack = regs[esp];
        mark(0xdbef1u);
        state_.flags.logic(regs[ebx] & 0x1883u, 4);
        mark(0xdbef7u);
        state_.xmm[0] = load(stack + 0x10u);
        scale(0xdbefdu, 0xdbf03u, 0xdbf07u, stack + 0x18u, stack + 0x24u);
        scale(0xdbf0du, 0xdbf13u, 0xdbf17u, stack + 0x1cu, stack + 0x28u);
        scale(0xdbf1du, 0xdbf23u, 0xdbf27u, stack + 0x20u, stack + 0x2cu);
        mark(0xdbf2du);
        if (!state_.flags.zf) {
            mark(0xdbf2fu);
            state_.flags.scalar_compare(state_.xmm[0], load(address(0x452000u, 0x456918u)), false);
            mark(0xdbf36u);
            if (state_.flags.cf || state_.flags.zf) return skip();
        }
        mark(0xdbf3cu);
        state_.flags.minus(regs[esi], 12u, 4);
        mark(0xdbf3fu);
        if (!state_.flags.cf && !state_.flags.zf) return skip();
        mark(0xdbf45u);
        regs[eax] = read(address(0xdb14cu, 0xdc09cu) + regs[esi], 1);
        mark(0xdbf4cu);
        return read(address(0xdb134u, 0xdc084u) + regs[eax] * 4u);
    }

private:
    enum Register { eax = 0, ebx = 3, esp = 4, esi = 6 };
    State &state_;
    ObservePc observe_pc_;
    Multiply multiply_;

    std::uint32_t address(std::uint32_t disc, std::uint32_t update) const {
        return state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : disc;
    }
    std::uint32_t skip() const { return address(0xdb07cu, 0xdbfccu); }
    std::uint32_t mark(std::uint32_t actual) {
        const auto pc = observe_pc_(actual - 0xf50u, actual);
        if (state_.services.instruction) state_.services.instruction(pc);
        return pc;
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    __m128 load(std::uint32_t address) { return _mm_set_ss(physics_step_detail::f(read(address))); }
    void scale(std::uint32_t load_pc, std::uint32_t multiply_pc, std::uint32_t store_pc,
               std::uint32_t vector, std::uint32_t result) {
        auto &xmm = state_.xmm;
        mark(load_pc);
        xmm[1] = load(vector);
        mark(multiply_pc);
        xmm[1] = multiply_(xmm[1], xmm[0]);
        physics_step_detail::w(state_.memory, state_.observe, mark(store_pc), result, 4,
                               physics_step_detail::u(_mm_cvtss_f32(xmm[1])));
    }
};

template<class State, class ObservePc>
class DamageBipedImpulse {
public:
    DamageBipedImpulse(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class Origin, class Deliver>
    void apply(Origin origin, Deliver deliver) {
        auto &regs = state_.gp;
        const auto stack = regs[esp];
        mark(0xe0e0eu);
        regs[esi] = stack + 0x20u;
        mark(0xe0e12u);
        regs[eax] = regs[ebp];
        state_.push(mark(0xe0e14u), address(0xdfef9u, 0xe0e19u));
        origin(state_);

        mark(0xe0e19u);
        state_.set(eax, read(stack + 0x3cu, 1), 1, 0);
        mark(0xe0e1du);
        state_.set(eax, state_.flags.minus(0, state_.reg(eax, 1, 0), 1), 1, 0);
        mark(0xe0e1fu);
        regs[edx] = stack + 0x2cu;
        mark(0xe0e23u);
        regs[ecx] = regs[esi];
        mark(0xe0e25u);
        regs[eax] = state_.flags.borrow(regs[eax], regs[eax], 4);
        mark(0xe0e27u);
        regs[eax] = state_.flags.logic(regs[eax] & regs[edx], 4);
        mark(0xe0e29u);
        state_.set(ebx, state_.flags.minus(0, state_.reg(ebx, 1, 0), 1), 1, 0);
        state_.push(mark(0xe0e2bu), regs[eax]);
        mark(0xe0e2cu);
        regs[eax] = regs[esp] + 0x18u;
        mark(0xe0e30u);
        regs[ebx] = state_.flags.borrow(regs[ebx], regs[ebx], 4);
        mark(0xe0e32u);
        regs[ebx] = state_.flags.logic(regs[ebx] & regs[eax], 4);
        state_.push(mark(0xe0e34u), regs[ebx]);
        state_.push(mark(0xe0e35u), regs[ecx]);
        state_.push(mark(0xe0e36u), 0xffffffffu);
        state_.push(mark(0xe0e38u), regs[ebp]);
        state_.push(mark(0xe0e39u), address(0xdff1eu, 0xe0e3eu));
        deliver(state_);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi };
    State &state_;
    ObservePc observe_pc_;

    std::uint32_t address(std::uint32_t disc, std::uint32_t update) const {
        return state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : disc;
    }
    std::uint32_t mark(std::uint32_t actual) {
        const auto pc = observe_pc_(actual - 0xf20u, actual);
        if (state_.services.instruction) state_.services.instruction(pc);
        return pc;
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
};

} // namespace halo2::native_tu15_damage_impulse_delivery
