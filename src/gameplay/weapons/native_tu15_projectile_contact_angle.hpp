#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_angle {

namespace detail {
using namespace physics_step_detail;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;

template<class State>
class Angle {
    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;
    decltype(State::xmm) &x = state.xmm;

    void at(unsigned pc) { state.instruction_literal(pc); }
    __m128 scalar(unsigned pc, std::uint32_t address) {
        at(pc);
        return _mm_set_ss(f(r(state.memory, address, 4)));
    }
    void copy(unsigned pc, unsigned dest, unsigned src) { at(pc); x[dest] = x[src]; }
    void mul(unsigned pc, unsigned dest, unsigned src) { at(pc); x[dest] = ordered_mul_ss(x[dest], x[src]); }
    void add(unsigned pc, unsigned dest, unsigned src) { at(pc); x[dest] = ordered_add_ss(x[dest], x[src]); }
    void compare(unsigned pc, unsigned lhs, unsigned rhs) { at(pc); flags.scalar_compare(x[lhs], x[rhs], false); }
    void save(unsigned pc, unsigned offset, unsigned src) {
        at(pc);
        w(state.memory, state.observe, pc, gp[4] + offset, 4, u(_mm_cvtss_f32(x[src])));
    }

    bool measure_lengths() {
        at(0x11f7e0u); gp[4] = flags.minus(gp[4], 8u, 4);
        x[6] = scalar(0x11f7e3u, gp[2] + 4u);
        x[5] = scalar(0x11f7e8u, gp[2] + 8u);
        x[4] = scalar(0x11f7edu, gp[1]);
        x[3] = scalar(0x11f7f1u, gp[1] + 4u);
        x[2] = scalar(0x11f7f6u, gp[1] + 8u);
        x[1] = scalar(0x11f7fbu, gp[2]);
        at(0x11f7ffu); x[0] = _mm_setzero_ps();
        copy(0x11f802u, 7, 6);
        mul(0x11f805u, 7, 6);
        copy(0x11f809u, 6, 5);
        mul(0x11f80cu, 6, 5);
        copy(0x11f810u, 5, 4);
        mul(0x11f813u, 5, 4);
        copy(0x11f817u, 4, 3);
        mul(0x11f81au, 4, 3);
        mul(0x11f81eu, 1, 1);
        add(0x11f822u, 1, 7);
        copy(0x11f826u, 3, 2);
        add(0x11f829u, 5, 4);
        mul(0x11f82du, 3, 2);
        add(0x11f831u, 1, 6);
        add(0x11f835u, 5, 3);
        mul(0x11f839u, 1, 5);
        at(0x11f83du); flags.scalar_compare(x[1], x[0], true);
        at(0x11f840u); state.set(0, flags.bits() | 2u, 1, 8);
        at(0x11f841u); flags.logic(state.reg(0, 1, 8) & 0x44u, 1);
        save(0x11f844u, 0u, 0);
        at(0x11f849u);
        return flags.pf;
    }

    // Clamp 2 cos²(theta) − 1 into the source acos domain. The original
    // keeps the signed dot product separately to recover the obtuse angle.
    void prepare_cosine() {
        x[2] = scalar(0x11f84fu, gp[2] + 8u);
        x[2] = ordered_mul_ss(x[2], scalar(0x11f854u, gp[1] + 8u));
        x[0] = scalar(0x11f859u, gp[2] + 4u);
        x[0] = ordered_mul_ss(x[0], scalar(0x11f85eu, gp[1] + 4u));
        add(0x11f863u, 2, 0);
        x[0] = scalar(0x11f867u, gp[2]);
        x[0] = ordered_mul_ss(x[0], scalar(0x11f86bu, gp[1]));
        add(0x11f86fu, 2, 0);
        copy(0x11f873u, 0, 2);
        at(0x11f876u); x[0] = _mm_div_ss(x[0], x[1]);
        x[1] = scalar(0x11f87au, 0x46a0d0u);
        mul(0x11f882u, 0, 2);
        x[0] = ordered_mul_ss(x[0], scalar(0x11f886u, 0x46a11cu));
        save(0x11f88eu, 4u, 2);
        x[2] = scalar(0x11f894u, 0x46a0dcu);
        at(0x11f89cu); x[0] = _mm_sub_ss(x[0], x[1]);
        compare(0x11f8a0u, 2, 0);
        at(0x11f8a3u);
        if (!flags.cf && !flags.zf) {
            copy(0x11f8a5u, 0, 2);
            at(0x11f8a8u);
        } else {
            compare(0x11f8aau, 0, 1);
            at(0x11f8adu);
            if (!flags.cf && !flags.zf) {
                copy(0x11f8afu, 0, 1);
                at(0x11f8b2u);
            } else {
                compare(0x11f8b4u, 2, 0);
                at(0x11f8b7u);
                if (!flags.cf && !flags.zf) {
                    save(0x11f8b9u, 0u, 2);
                    at(0x11f8beu);
                    return;
                }
                compare(0x11f8c0u, 0, 1);
                save(0x11f8c3u, 0u, 1);
                at(0x11f8c8u);
                if (!flags.cf && !flags.zf) return;
            }
        }
        save(0x11f8cau, 0u, 0);
    }

    void push_cosine() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        native_raw_x87_detail::Scope<State> fp(state);
        std::uint32_t bits;
        fp.io([&] { at(0x11f8cfu); bits = r(state.memory, gp[4], 4); });
        fp.require_capacity(1);
        asm volatile("flds %0" :: "m"(bits) : "st");
#else
        throw std::runtime_error("Original TU1.5 contact angle x87 backend unavailable");
#endif
    }

    void save_half_angle() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        native_raw_x87_detail::Scope<State> fp(state);
        std::uint32_t factor;
        fp.io([&] { at(0x11f8dfu); factor = r(state.memory, 0x46a0ccu, 4); });
        asm volatile("fmuls %0" :: "m"(factor) : "st");
        fp.io([&] { at(0x11f8e5u); });
        native_projectile_abi::spill_single(fp, state, 0x11f8e5u, gp[4], true);
#else
        throw std::runtime_error("Original TU1.5 contact angle x87 backend unavailable");
#endif
    }

    void restore(unsigned pc) {
        at(pc); gp[4] = flags.plus(gp[4], 8u, 4);
        at(pc + 3u); state.pop();
    }

public:
    explicit Angle(State &state) : state(state) {}

    template<class Acos>
    void run(Acos &acos) {
        if (measure_lengths()) {
            prepare_cosine();
            push_cosine();
            at(0x11f8d2u);
            native_two_bone_solve::push_word(state, 0x11f8d2u, 0x11f8d7u);
            acos(state);
            at(0x11f8d7u); x[0] = _mm_setzero_ps();
            flags.scalar_compare(x[0], scalar(0x11f8dau, gp[4] + 4u), false);
            save_half_angle();
            at(0x11f8e8u);
            if (!flags.cf && !flags.zf) {
                x[0] = scalar(0x11f8eau, 0x556554u);
                x[0] = _mm_sub_ss(x[0], scalar(0x11f8f2u, gp[4]));
                restore(0x11f8f7u);
                return;
            }
        }
        x[0] = scalar(0x11f8fbu, gp[4]);
        restore(0x11f900u);
    }
};
} // namespace detail

template<class State, class Acos>
void between(State &state, Acos &&acos) {
    detail::Angle<State>(state).run(acos);
}

} // namespace halo2::native_projectile_contact_angle
