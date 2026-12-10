#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_response_20e6c3.hpp"

namespace halo2::native_vehicle_contact_impulse_20ecf7_detail {
using namespace physics_vehicle_motion_detail;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_vehicle_wheel_response_20e6c3_detail::ordered_divide_ss;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::array<std::uint32_t, 6> motion_types{
    0x31d520u, 0x31e2f0u, 0x2e8cf0u, 0x31dd70u, 0x31edf0u, 0x31ede0u,
};
inline constexpr std::uint32_t motion_type_call = 0x20a44du;
inline constexpr std::uint32_t velocity_call = 0x20a589u;
inline constexpr std::uint32_t velocity_owner = 0x1d92c0u;
inline constexpr std::uint32_t projection = 0x20a592u;

struct ContactImpulse {
    MotionState &state;
    std::array<std::uint32_t, 8> &gp = state.gp;
    __m128 (&xmm)[8] = state.xmm;
    const std::uint32_t &stack = gp[esp];
    const std::uint32_t &contact = gp[edi];
    const std::uint32_t &normal = gp[ebp];

    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    void type_site(std::uint32_t pc) {
        // These type getters belong to the actual TU1.5 world image. The
        // vehicle observation map owns the caller's canonical sites only.
        if (const auto *remap = state.services.instruction.target<PhysicsInstructionRemapTu15>()) {
            if (remap->source && remap->source->instruction) remap->source->instruction(pc);
        } else {
            at(pc);
        }
    }
    std::uint32_t word(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(word(pc, address))); }
    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, value);
    }

    bool has_impulse() {
        xmm[0] = scalar(0x20a3f7u, contact + 0x88u);
        state.flags.scalar_compare(xmm[0], scalar(0x20a3ffu, 0x46a0e8u), false);
        at(0x20a406u);
        return !state.flags.cf && !state.flags.zf;
    }

    // The contacted component and its body slot are selected by the retained
    // datums and the original per-contact record, before either owner is called.
    bool select_body() {
        at(0x20a40cu);
        gp[eax] = state.flags.logic(gp[eax] & 0xffffu, 4);
        at(0x20a411u);
        gp[esi] = gp[eax] * 5u;
        gp[eax] = word(0x20a414u, 0x52be5cu);
        gp[ecx] = word(0x20a419u, gp[eax] + 0x44u);
        at(0x20a41cu);
        gp[esi] = state.flags.shift(gp[esi], 5u, 4);
        at(0x20a41fu);
        gp[esi] = state.flags.plus(gp[esi], gp[ecx], 4);
        at(0x20a421u);
        gp[ecx] = gp[edx];
        gp[eax] = word(0x20a423u, gp[ecx] + 0x28u);
        gp[edx] = word(0x20a426u, gp[esi] + 0x70u);
        store(0x20a429u, stack + 0x28u, gp[eax]);
        at(0x20a42du);
        gp[eax] *= 3u;
        at(0x20a430u);
        gp[eax] = state.flags.shift(gp[eax], 5u, 4);
        store(0x20a433u, stack + 0x14u, gp[eax]);
        gp[eax] = word(0x20a437u, gp[eax] + gp[edx] + 0x40u);
        state.set(ecx, word(0x20a43bu, gp[eax] + 0x40u, 1), 1);
        at(0x20a43eu);
        state.flags.logic(state.reg(ecx, 1), 1);
        at(0x20a440u);
        return state.flags.zf;
    }

    template<class Dispatch>
    bool receives_impulse(Dispatch &dispatch) {
        gp[eax] = word(0x20a446u, gp[eax] + 0x3cu);
        gp[edx] = word(0x20a449u, gp[eax]);
        at(0x20a44bu);
        gp[ecx] = gp[eax];
        const auto target = word(motion_type_call, gp[edx] + 0x18u);
        state.push(motion_type_call, 0x20ed50u);
        const auto type = std::find(motion_types.begin(), motion_types.end(), target);
        if (type == motion_types.end()) {
            dispatch(state, target, motion_type_call, false);
        } else {
            type_site(target);
            gp[eax] = 2u + static_cast<std::uint32_t>(type - motion_types.begin());
            type_site(target + 5u);
            state.pop();
        }
        at(0x20a450u);
        state.flags.minus(gp[eax], 6u, 4);
        at(0x20a453u);
        return !state.flags.zf;
    }

    bool nonzero_or_unordered(std::uint32_t compare_pc, std::uint32_t flags_pc, std::uint32_t parity_pc,
                              std::uint32_t branch_pc, __m128 value) {
        at(compare_pc);
        state.flags.scalar_compare(value, xmm[2], true);
        at(flags_pc);
        state.set(eax, state.flags.bits() | 2u, 1, 8);
        at(parity_pc);
        state.flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(branch_pc);
        return state.flags.pf;
    }

    void reciprocal_mass_bound() {
        gp[edx] = word(0x20a459u, 0x51df54u);
        gp[eax] = static_cast<std::uint32_t>(std::bit_cast<std::int16_t>(
            static_cast<std::uint16_t>(word(0x20a45fu, gp[edx] + 2u, 2))));
        gp[ecx] = word(0x20a463u, gp[esi] + 0x70u);
        at(0x20a466u);
        xmm[2] = _mm_setzero_ps();
        xmm[4] = scalar(0x20a469u, 0x46a0d0u);
        at(0x20a471u);
        xmm[3] = _mm_cvtsi32_ss(xmm[3], si(gp[eax]));
        gp[eax] = word(0x20a475u, stack + 0x14u);
        gp[eax] = word(0x20a479u, gp[eax] + gp[ecx] + 0x40u);
        gp[ecx] = word(0x20a47du, gp[eax] + 0x3cu);
        xmm[1] = scalar(0x20a480u, gp[ecx] + 0x2cu);
        xmm[3] = ordered_mul_ss(xmm[3], scalar(0x20a485u, stack + 0x94u));

        if (nonzero_or_unordered(0x20a48eu, 0x20a491u, 0x20a492u, 0x20a495u, xmm[1])) {
            at(0x20a497u);
            xmm[0] = xmm[4];
            at(0x20a49au);
            xmm[0] = ordered_divide_ss(xmm[0], xmm[1]);
            at(0x20a49eu);
            state.flags.scalar_compare(xmm[4], xmm[0], false);
            at(0x20a4a1u);
            if (state.flags.cf || state.flags.zf) {
                xmm[0] = scalar(0x20a4a8u, gp[ecx] + 0x2cu);
                if (nonzero_or_unordered(0x20a4adu, 0x20a4b0u, 0x20a4b1u, 0x20a4b4u, xmm[0])) {
                    at(0x20a4b6u);
                    xmm[2] = xmm[4];
                    at(0x20a4b9u);
                    xmm[2] = ordered_divide_ss(xmm[2], xmm[0]);
                }
                return;
            }
        }
        at(0x20a4a3u);
        xmm[2] = xmm[4];
        at(0x20a4a6u);
    }

    void bound_velocity_delta() {
        gp[eax] = word(0x20a4bdu, stack + 0x5a0u);
        xmm[0] = scalar(0x20a4c4u, gp[eax] + 0x6cu);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0x20a4c9u, 0x46a4b0u));
        at(0x20a4d1u);
        state.flags.scalar_compare(xmm[0], xmm[2], false);
        xmm[1] = scalar(0x20a4d4u, gp[eax] + 0x6cu);
        xmm[1] = ordered_mul_ss(xmm[1], scalar(0x20a4d9u, 0x4500b4u));
        at(0x20a4e1u);
        if (!state.flags.cf && !state.flags.zf) {
            at(0x20a4e3u);
            xmm[1] = xmm[0];
            at(0x20a4e6u);
        } else {
            at(0x20a4e8u);
            state.flags.scalar_compare(xmm[2], xmm[1], false);
            at(0x20a4ebu);
            if (state.flags.cf || state.flags.zf) {
                at(0x20a4edu);
                xmm[1] = xmm[2];
            }
        }
        xmm[0] = scalar(0x20a4f0u, contact + 0xa8u);
        at(0x20a4f8u);
        xmm[0] = ordered_add_ss(xmm[0], xmm[4]);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0x20a4fcu, 0x46a0ccu));
        at(0x20a504u);
        xmm[0] = ordered_divide_ss(xmm[0], xmm[1]);
        xmm[1] = scalar(0x20a508u, 0x46a128u);
        at(0x20a510u);
        state.flags.scalar_compare(xmm[1], xmm[3], false);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0x20a513u, contact + 0x88u));
        at(0x20a51bu);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[0]);
        at(0x20a51fu);
        xmm[2] = xmm[1];
        at(0x20a522u);
        if (state.flags.cf || state.flags.zf) {
            at(0x20a524u);
            xmm[2] = xmm[3];
        }
        at(0x20a527u);
        state.flags.scalar_compare(xmm[0], xmm[2], false);
        at(0x20a52au);
        if (!state.flags.cf && !state.flags.zf) {
            at(0x20a52cu);
            state.flags.scalar_compare(xmm[1], xmm[3], false);
            at(0x20a52fu);
            xmm[0] = xmm[1];
            at(0x20a532u);
            if (state.flags.cf || state.flags.zf) {
                at(0x20a534u);
                xmm[0] = xmm[3];
            }
        }
    }

    template<class Dispatch>
    void add_body_velocity(Dispatch &dispatch) {
        xmm[1] = scalar(0x20a537u, gp[edx] + 4u);
        gp[ecx] = word(0x20a53cu, stack + 0x28u);
        at(0x20a540u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        xmm[1] = ordered_mul_ss(xmm[1], scalar(0x20a544u, 0x46a0dcu));
        xmm[0] = scalar(0x20a54cu, normal);
        at(0x20a551u);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[1]);
        store(0x20a555u, stack + 0x110u, u(_mm_cvtss_f32(xmm[0])));
        xmm[0] = scalar(0x20a55eu, normal + 4u);
        at(0x20a563u);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[1]);
        store(0x20a567u, stack + 0x114u, u(_mm_cvtss_f32(xmm[0])));
        xmm[0] = scalar(0x20a570u, normal + 8u);
        at(0x20a575u);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[1]);
        at(0x20a579u);
        gp[edx] = stack + 0x110u;
        store(0x20a580u, stack + 0x118u, u(_mm_cvtss_f32(xmm[0])));
        at(velocity_call);
        state.push(velocity_call, 0x20ee8eu);
        dispatch(state, velocity_owner, velocity_call, false);
    }
};

template<class Dispatch>
void bridge(MotionState &state, Dispatch &&dispatch) {
    ContactImpulse impulse{state};
    if (!impulse.has_impulse()) return;
    if (impulse.select_body() && impulse.receives_impulse(dispatch)) {
        impulse.reciprocal_mass_bound();
        impulse.bound_velocity_delta();
        impulse.add_body_velocity(dispatch);
    }
    state.gp[esi] = impulse.word(0x20a58eu, impulse.stack + 0x24u);
}
} // namespace halo2::native_vehicle_contact_impulse_20ecf7_detail
