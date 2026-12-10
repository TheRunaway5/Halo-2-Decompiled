#pragma once

#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_isotropic_motion_impulse {

inline constexpr std::uint32_t point_entry = 0x323c80u;
inline constexpr std::uint32_t secondary_entry = 0x323e00u;

template<class State>
class MotionImpulse {
public:
    explicit MotionImpulse(State &state) : state_(state) {}

    void apply_point() {
        using namespace native_packed_sse;
        auto &gp = state_.gp;
        auto &x = state_.xmm;
        const auto motion = gp[ecx];
        open_frame(point_entry);
        at(0x323c83u);
        align_stack();
        at(0x323c86u);
        gp[esp] = state_.flags.minus(gp[esp], 0x10u, 4);

        gp[eax] = word(0x323c89u, motion + 0x2cu);
        gp[edx] = word(0x323c8cu, gp[ebp] + 0xcu);
        spill_scalar(0x323c8fu, gp[eax]);
        x[0] = _mm_set_ss(physics_step_detail::f(word(0x323c93u, gp[esp] + 0xcu)));
        gp[eax] = word(0x323c99u, gp[ebp] + 8u);
        x[1] = vector(0x323c9cu, gp[eax]);
        at(0x323c9fu);
        x[2] = x[0];
        at(0x323ca2u);
        x[2] = broadcast<0>(x[0]);
        x[0] = vector(0x323ca6u, motion + 0x40u);
        at(0x323caau);
        x[2] = multiply(x[2], x[1]);
        at(0x323cadu);
        x[0] = add(x[0], x[2]);
        write_vector(0x323cb0u, motion + 0x40u, x[0]);

        // Torque is the world-space offset crossed with the impulse. This
        // motion uses one inverse inertia scalar in all three axes.
        x[1] = vector(0x323cb4u, motion + 0x70u);
        x[0] = vector(0x323cb8u, gp[edx]);
        gp[edx] = word(0x323cbbu, motion + 0x10u);
        at(0x323cbeu);
        x[0] = subtract(x[0], x[1]);
        x[1] = vector(0x323cc1u, gp[eax]);
        at(0x323cc4u);
        x[3] = x[1];
        at(0x323cc7u);
        x[3] = _mm_shuffle_ps(x[3], x[1], 0xc9);
        at(0x323ccbu);
        x[4] = x[0];
        at(0x323cceu);
        x[4] = _mm_shuffle_ps(x[4], x[0], 0xd2);
        at(0x323cd2u);
        x[4] = multiply(x[4], x[3]);
        at(0x323cd5u);
        x[3] = x[1];
        at(0x323cd8u);
        x[3] = _mm_shuffle_ps(x[3], x[1], 0xd2);
        at(0x323cdcu);
        x[1] = x[0];
        at(0x323cdfu);
        x[1] = _mm_shuffle_ps(x[1], x[0], 0xc9);
        spill_scalar(0x323ce3u, gp[edx]);
        x[2] = _mm_set_ss(physics_step_detail::f(word(0x323ce7u, gp[esp] + 0xcu)));
        at(0x323cedu);
        x[1] = multiply(x[1], x[3]);
        at(0x323cf0u);
        x[1] = subtract(x[1], x[4]);
        at(0x323cf3u);
        x[0] = x[2];
        at(0x323cf6u);
        x[0] = broadcast<0>(x[2]);
        at(0x323cfau);
        x[0] = multiply(x[0], x[1]);
        x[1] = vector(0x323cfdu, motion + 0x50u);
        at(0x323d01u);
        x[1] = add(x[1], x[0]);
        write_vector(0x323d04u, motion + 0x50u, x[1]);
        close_frame(0x323d08u, 0x323d0au, 0x323d0bu, 8u);
    }

    void accumulate_secondary() {
        using namespace native_packed_sse;
        auto &gp = state_.gp;
        auto &x = state_.xmm;
        const auto accumulator = gp[ecx] + 0xd0u;
        open_frame(secondary_entry);
        gp[eax] = word(0x323e03u, gp[ebp] + 8u);
        x[0] = vector(0x323e06u, gp[eax]);
        x[1] = vector(0x323e09u, accumulator);
        at(0x323e10u);
        x[1] = add(x[1], x[0]);
        write_vector(0x323e13u, accumulator, x[1]);
        at(0x323e1au);
        align_stack();
        at(0x323e1du);
        physics_step_detail::w(state_.memory, state_.observe, 0x323e1du, accumulator + 0xcu, 4, 0x3f800000u);
        close_frame(0x323e27u, 0x323e29u, 0x323e2au, 4u);
    }

private:
    enum Register { eax, ecx, edx, esp = 4, ebp };
    State &state_;

    void at(std::uint32_t site) { state_.instruction_literal(site); }

    void open_frame(std::uint32_t site) {
        auto &gp = state_.gp;
        at(site);
        state_.push(site, gp[ebp]);
        at(site + 1u);
        gp[ebp] = gp[esp];
    }

    void align_stack() {
        auto &stack = state_.gp[esp];
        stack = state_.flags.logic(stack & 0xfffffff0u, 4);
    }

    void close_frame(std::uint32_t restore, std::uint32_t pop, std::uint32_t ret, std::uint32_t args) {
        auto &gp = state_.gp;
        at(restore);
        gp[esp] = gp[ebp];
        at(pop);
        gp[ebp] = state_.pop();
        at(ret);
        state_.pop();
        gp[esp] += args;
    }

    std::uint32_t word(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address, 4);
    }

    void spill_scalar(std::uint32_t site, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, state_.gp[esp] + 0xcu, 4, value);
    }

    __m128 vector(std::uint32_t site, std::uint32_t address) {
        at(site);
        if (address & 15u) throw std::runtime_error("Motion impulse source requires aligned MOVAPS");
        return physics_step_detail::v(state_.memory, address);
    }

    void write_vector(std::uint32_t site, std::uint32_t address, __m128 value) {
        at(site);
        if (address & 15u) throw std::runtime_error("Motion impulse destination requires aligned MOVAPS");
        physics_step_detail::vw(state_.memory, state_.observe, site, address, value);
    }
};

} // namespace halo2::native_tu15_isotropic_motion_impulse
