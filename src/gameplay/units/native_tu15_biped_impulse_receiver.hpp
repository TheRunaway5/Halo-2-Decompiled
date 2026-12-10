#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_biped_impulse_receiver {

template<class State>
class BipedImpulseReceiver {
public:
    explicit BipedImpulseReceiver(State &state) : state_(state) {}

    template<class Resolve>
    bool resolve_impulse(Resolve resolve) {
        auto &gp = state_.gp;
        auto &stack = gp[esp];
        const auto incoming = stack;
        mark(0xb98b0u);
        stack = state_.flags.minus(stack, 0x18u, 4);
        mark(0xb98b3u);
        gp[eax] = stack + 0xcu;
        state_.push(mark(0xb98b7u), gp[eax]);
        mark(0xb98b8u);
        gp[eax] = read(incoming + 0x14u);
        mark(0xb98bcu);
        gp[ecx] = stack + 4u;
        state_.push(mark(0xb98c0u), gp[ecx]);
        mark(0xb98c1u);
        gp[ecx] = read(incoming + 0x10u);
        mark(0xb98c5u);
        gp[edx] = stack + 0x34u;
        state_.push(mark(0xb98c9u), gp[edx]);
        mark(0xb98cau);
        gp[edx] = read(incoming + 0xcu);
        state_.push(mark(0xb98ceu), gp[eax]);
        mark(0xb98cfu);
        gp[eax] = read(incoming + 8u);
        state_.push(mark(0xb98d3u), gp[ecx]);
        mark(0xb98d4u);
        gp[ecx] = read(incoming + 4u);
        state_.push(mark(0xb98d8u), gp[edx]);
        state_.push(mark(0xb98d9u), gp[eax]);
        state_.push(mark(0xb98dau), gp[ecx]);
        state_.push(mark(0xb98dbu), address(0xb98e0u));
        resolve(state_);

        mark(0xb98e0u);
        state_.flags.logic(state_.reg(eax, 1), 1);
        mark(0xb98e2u);
        return state_.flags.zf;
    }

    std::uint32_t finish() {
        auto &stack = state_.gp[esp];
        mark(0xb994bu);
        stack = state_.flags.plus(stack, 0x18u, 4);
        mark(0xb994eu);
        const auto address = state_.pop();
        stack += 0x14u;
        return address;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp };
    State &state_;

    std::uint32_t address(std::uint32_t update) const {
        return state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : update - 0x1140u;
    }
    std::uint32_t mark(std::uint32_t update) {
        const auto pc = address(update);
        if (state_.services.instruction) state_.services.instruction(pc);
        return pc;
    }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory, address, 4); }
};

template<class State>
class ImpulseDependency {
public:
    explicit ImpulseDependency(State &state) : state_(state) {}

    bool has_no_dependency() {
        auto &gp = state_.gp;
        auto &stack = gp[esp];
        mark(0x1cd7f0u);
        stack = state_.flags.minus(stack, 0x124u, 4);
        mark(0x1cd7f6u);
        gp[eax] = read(state_.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x4ecbd0u : 0x4e78d0u);
        state_.push(mark(0x1cd7fbu), gp[ebp]);
        mark(0x1cd7fcu);
        gp[ebp] = read(stack + 0x12cu);
        state_.push(mark(0x1cd803u), gp[esi]);
        mark(0x1cd804u);
        gp[esi] = read(gp[eax] + 0x44u);
        mark(0x1cd807u);
        gp[eax] = gp[ebp];
        mark(0x1cd809u);
        gp[eax] = state_.flags.logic(gp[eax] & 0xffffu, 4);
        mark(0x1cd80eu);
        gp[ecx] = gp[eax] * 3u;
        state_.push(mark(0x1cd811u), gp[edi]);
        mark(0x1cd812u);
        gp[edi] = read(gp[esi] + gp[ecx] * 4u + 8u);
        mark(0x1cd816u);
        gp[ecx] = read(gp[edi] + 0xb4u);
        mark(0x1cd81cu);
        state_.set(eax, state_.flags.logic(0, 1), 1);
        mark(0x1cd81eu);
        state_.flags.minus(gp[ecx], 0xffffffffu, 4);
        physics_step_detail::w(state_.memory, state_.observe, mark(0x1cd821u), stack + 0xfu, 1, state_.reg(eax, 1));
        mark(0x1cd825u);
        return state_.flags.zf;
    }

    std::uint32_t finish() {
        auto &gp = state_.gp;
        mark(0x1cdb48u);
        gp[edi] = state_.pop();
        mark(0x1cdb49u);
        gp[esi] = state_.pop();
        mark(0x1cdb4au);
        gp[ebp] = state_.pop();
        mark(0x1cdb4bu);
        gp[esp] = state_.flags.plus(gp[esp], 0x124u, 4);
        mark(0x1cdb51u);
        const auto address = state_.pop();
        gp[esp] += 0x20u;
        return address;
    }

private:
    enum Register { eax = 0, ecx = 1, esp = 4, ebp, esi, edi };
    State &state_;

    std::uint32_t mark(std::uint32_t update) {
        const auto pc = state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : update - 0x5270u;
        if (state_.services.instruction) state_.services.instruction(pc);
        return pc;
    }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory, address, 4); }
};

} // namespace halo2::native_tu15_biped_impulse_receiver
