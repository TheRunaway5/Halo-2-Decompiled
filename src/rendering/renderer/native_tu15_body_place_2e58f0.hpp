#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_frame_motion_vector.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include <cmath>

namespace halo2::native_body_place_2e58f0 {

using namespace native_object_tick_detail::boundary;
using physics_step_detail::add;
using physics_step_detail::ext;
using physics_step_detail::f;
using physics_step_detail::mul;

// TU1.5 places a body by publishing its linear and angular corrections to
// the original motion object. The caller owns four stack arguments. Each
// child sees the original register packet, stack, flags and packed lanes.
template<class State, class Dispatch, class Spill>
class Placement {
    State &state_;
    Dispatch &dispatch_;
    Spill &spill_;
    const std::uint32_t *cursor_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;
    decltype(State::fp) &fp_ = state_.fp;
    decltype(State::xmm) &xmm_ = state_.xmm;

    void at(std::uint32_t site) {
        if (cursor_)
            state_.instruction_literal(site);
    }
    std::uint32_t word(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }
    __m128 vector(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::v(state_.memory, address);
    }
    void store_word(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }
    void store_vector(std::uint32_t site, std::uint32_t address, __m128 value) {
        at(site);
        physics_step_detail::vw(state_.memory, state_.observe, site, address, value);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state_.push(site, value);
    }
    std::uint32_t pop(std::uint32_t site) {
        at(site);
        return state_.pop();
    }
    void call(std::uint32_t site, std::uint32_t continuation, std::uint32_t target) {
        push(site, continuation);
        dispatch_(state_, target, site);
    }
    void load_extended(std::uint32_t site, std::uint32_t address) {
        fp_.push(ext(f(word(site, address))));
    }
    void spill_extended(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto value = spill_(fp_.st(0), fp_.status);
        physics_step_detail::w(state_.memory, state_.observe, site, address, 4, value);
    }
    void compare_extended(std::uint32_t site, std::uint32_t address) {
        fp_.comparison(ext(f(word(site, address))), 1);
    }
    void absolute_extended() {
        fp_.st(0) = std::fabs(fp_.st(0));
        fp_.status &= ~0x200u;
    }
    void test_x87_condition(unsigned mask) {
        state_.set(eax, fp_.word(), 2, 0);
        flags_.logic((gp_[eax] >> 8u) & mask, 1);
    }
    std::uint32_t local(unsigned offset) const { return gp_[esp] + offset; }
    std::uint32_t argument(unsigned offset) const { return gp_[ebp] + offset; }

    void begin() {
        push(0x2e58f0u, gp_[ebp]);
        gp_[ebp] = gp_[esp];
        gp_[esp] = flags_.minus(flags_.logic(gp_[esp] & 0xfffffff0u, 4), 0x44u, 4);
        push(0x2e58f9u, gp_[ebx]);
        gp_[ebx] = word(0x2e58fau, argument(0xcu));
        push(0x2e58fdu, gp_[esi]);
        gp_[esi] = word(0x2e58feu, argument(0x14u));
        push(0x2e5901u, gp_[edi]);
        gp_[edi] = word(0x2e5902u, gp_[esi] + 0x3cu);
    }

    void first_correction() {
        gp_[eax] = gp_[edi] + 0x20u;
        if (!native_frame_motion_vector::rotate(state_,cursor_,gp_[eax],gp_[ebx])) {
            push(0x2e5908u, gp_[eax]);
            push(0x2e5909u, gp_[ebx]);
            gp_[ecx] = local(0x38u);
            call(0x2e590eu, 0x2e5913u, 0x2e5810u);
        }

        gp_[ecx] = word(0x2e5913u, argument(8u));
        xmm_[1] = vector(0x2e5916u, gp_[ecx]);
        gp_[edx] = word(0x2e5919u, argument(0x10u));
        xmm_[2] = vector(0x2e591cu, gp_[edi] + 0x70u);
        xmm_[0] = native_tu15_leaves::ordered_add_ps(vector(0x2e5920u, local(0x30u)), xmm_[1]);
        store_word(0x2e5928u, local(0x1cu), gp_[edx]);
        xmm_[1] = _mm_set_ss(f(word(0x2e592cu, local(0x1cu))));
        xmm_[0] = _mm_sub_ps(xmm_[0], xmm_[2]);
        gp_[eax] = local(0x1bu);
        xmm_[2] = native_tu15_leaves::ordered_mul_ps(_mm_shuffle_ps(xmm_[1], xmm_[1], 0), xmm_[0]);
        push(0x2e5943u, gp_[eax]);
        gp_[ecx] = gp_[esi];
        store_vector(0x2e5946u, local(0x44u), xmm_[2]);
        call(0x2e594bu, 0x2e5950u, 0x315c90u);
    }

    void check_wake(std::uint32_t status, std::uint32_t body_link,
                    std::uint32_t wake, std::uint32_t continuation) {
        flags_.minus(word(status, gp_[eax], 1), 0u, 1);
        if (!flags_.zf)
            return;
        gp_[eax] = word(body_link, gp_[esi] + 0x44u);
        if (flags_.logic(gp_[eax], 4) != 0) {
            gp_[ecx] = gp_[esi];
            call(wake, continuation, 0x315cb0u);
        }
    }

    void motion_method(std::uint32_t motion, std::uint32_t vtable, unsigned output,
                       std::uint32_t argument_site, std::uint32_t method,
                       std::uint32_t continuation, unsigned slot) {
        gp_[ecx] = word(motion, gp_[esi] + 0x3cu);
        gp_[edx] = word(vtable, gp_[ecx]);
        gp_[eax] = local(output);
        if (native_frame_motion_vector::complete(state_,cursor_,
                {method,gp_[esp],gp_[ecx],gp_[edx],gp_[eax]})) return;
        push(argument_site, gp_[eax]);
        const auto target = word(method, gp_[edx] + slot);
        call(method, continuation, target);
    }

    void compare_rotation() {
        gp_[ecx] = word(0x2e5970u, gp_[esi] + 0x3cu);
        gp_[ecx] = flags_.plus(gp_[ecx], 0x30u, 4);
        push(0x2e5976u, gp_[ecx]);
        push(0x2e5977u, gp_[ebx]);
        gp_[ecx] = local(0x38u);
        call(0x2e597cu, 0x2e5981u, 0x2e56a0u);
        gp_[ecx] = local(0x30u);
        call(0x2e5985u, 0x2e598au, 0x1e1010u);
    }

    bool measure_angle() {
        load_extended(0x2e598au, local(0x3cu));
        absolute_extended();
        spill_extended(0x2e5990u, local(0x1cu));
        absolute_extended();
        compare_extended(0x2e5996u, 0x46a0d0u);
        test_x87_condition(1u);
        if (!flags_.zf) {
            const auto magnitude = word(0x2e59c4u, local(0x1cu));
            if (!native_frame_motion_vector::measure(state_,cursor_,magnitude)) {
                fp_.push(ext(f(magnitude)));
                call(0x2e59c8u, 0x2e59cdu, 0x32ccd8u);
            }
        } else {
            load_extended(0x2e59a3u, local(0x1cu));
            compare_extended(0x2e59a7u, 0x46a0e8u);
            test_x87_condition(0x41u);
            if (flags_.zf)
                load_extended(0x2e59b4u, 0x46a0e8u);
            else
                load_extended(0x2e59bcu, 0x41c3b0u);
        }
        const auto angle = fp_.st(0);
        fp_.st(0) = add(angle, angle);
        spill_extended(0x2e59cfu, local(0x1cu));
        compare_extended(0x2e59d3u, 0x46a180u);
        test_x87_condition(5u);
        return flags_.pf;
    }

    void angular_correction() {
        if (!measure_angle()) {
            xmm_[0] = _mm_setzero_ps();
            store_vector(0x2e59e3u, local(0x20u), xmm_[0]);
            return;
        }
        gp_[edx] = local(0x20u);
        push(0x2e59eeu, gp_[edx]);
        gp_[ecx] = local(0x34u);
        call(0x2e59f3u, 0x2e59f8u, 0x2e5760u);
        load_extended(0x2e59f8u, local(0x1cu));
        fp_.st(0) = mul(fp_.st(0), ext(f(word(0x2e59fcu, argument(0x10u)))));
        xmm_[1] = vector(0x2e59ffu, local(0x20u));
        spill_extended(0x2e5a04u, local(0x1cu));
        fp_.pop();
        xmm_[0] = _mm_set_ss(f(word(0x2e5a08u, local(0x1cu))));
        xmm_[2] = native_tu15_leaves::ordered_mul_ps(_mm_shuffle_ps(xmm_[0], xmm_[0], 0), xmm_[1]);
        store_vector(0x2e5a18u, local(0x20u), xmm_[2]);
    }

    void finish() {
        gp_[edi] = pop(0x2e5a49u);
        gp_[esi] = pop(0x2e5a4au);
        gp_[ebx] = pop(0x2e5a4bu);
        gp_[esp] = gp_[ebp];
        gp_[ebp] = pop(0x2e5a4eu);
        (void)pop(0x2e5a4fu);
    }

public:
    Placement(State &state, Dispatch &dispatch, Spill &spill, const std::uint32_t *cursor)
        : state_(state), dispatch_(dispatch), spill_(spill), cursor_(cursor) {}

    void run() {
        begin();
        first_correction();
        check_wake(0x2e5950u, 0x2e5955u, 0x2e595eu, 0x2e5963u);
        motion_method(0x2e5963u, 0x2e5966u, 0x40u, 0x2e596cu, 0x2e596du, 0x2e5970u, 0x50u);
        compare_rotation();
        angular_correction();
        gp_[eax] = local(0x1bu);
        push(0x2e5a21u, gp_[eax]);
        gp_[ecx] = gp_[esi];
        call(0x2e5a24u, 0x2e5a29u, 0x315c90u);
        check_wake(0x2e5a29u, 0x2e5a2eu, 0x2e5a37u, 0x2e5a3cu);
        motion_method(0x2e5a3cu, 0x2e5a3fu, 0x20u, 0x2e5a45u, 0x2e5a46u, 0x2e5a49u, 0x54u);
        finish();
    }
};

template<class State, class Dispatch, class Spill>
bool run(State &state, Dispatch dispatch, Spill spill) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *setting = std::getenv("HALO2_REFERENCE_BODY_PLACE_2E58F0");
        return setting && *setting;
    }();
    std::uint32_t *cursor = nullptr;
    if (!native_object_tick_detail::admitted(state, 0x2e58f0u, 0x2e5a4fu, cursor, reference))
        return false;
    if (!native_required_owner_policy_detail::preserves_instruction_policy(state.services))
        return false;
    Placement{state, dispatch, spill, cursor}.run();
    return true;
#else
    (void)state;
    (void)dispatch;
    (void)spill;
    return false;
#endif
}

} // namespace halo2::native_body_place_2e58f0
