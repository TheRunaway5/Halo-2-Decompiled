#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_incident_vector {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_tu15_leaves::ordered_mul_ss;

class Frame {
    using Fp = native_raw_x87_detail::Scope<WorldState>;
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &xmm = state.xmm;

    std::uint32_t slot(unsigned offset) const { return gp[4] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    void save(std::uint32_t pc, unsigned offset, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, slot(offset), 4, value);
    }
    __m128 scalar(std::uint32_t pc, unsigned offset) {
        at(pc);
        return _mm_set_ss(f(r(state.memory, slot(offset), 4)));
    }

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    void mark(Fp &fp, std::uint32_t pc) { fp.io([&] { at(pc); }); }
    void load_fp(Fp &fp, std::uint32_t pc, std::uint32_t address) {
        std::uint32_t bits;
        fp.io([&] { at(pc); bits = r(state.memory, address, 4); });
        fp.require_capacity(1);
        asm volatile("flds %0" :: "m"(bits) : "st");
    }
    void multiply_fp(Fp &fp, std::uint32_t pc, unsigned offset) {
        std::uint32_t bits;
        fp.io([&] { at(pc); bits = r(state.memory, slot(offset), 4); });
        asm volatile("fmuls %0" :: "m"(bits) : "st");
    }

    void evaluate_length() {
        Fp fp(state);
        load_fp(fp, 0xffabbu, slot(0x38u));
        multiply_fp(fp, 0xffabfu, 0x38u);
        fp.io([&] {
            at(0xffac3u); gp[2] = r(state.memory, gp[0] + 4u, 4);
            at(0xffac6u); gp[0] = r(state.memory, gp[0] + 8u, 4);
            save(0xffac9u, 0x40u, gp[0]);
        });
        load_fp(fp, 0xffacdu, slot(0x40u));
        multiply_fp(fp, 0xffad1u, 0x40u);
        fp.io([&] {
            save(0xffad5u, 0x3cu, gp[2]);
            at(0xffad9u); xmm[2] = _mm_set_ss(f(r(state.memory, 0x46a0d0u, 4)));
            at(0xffae1u); xmm[1] = _mm_setzero_ps();
        });
        mark(fp, 0xffae4u);
        asm volatile("faddp %%st(0),%%st(1)" ::: "st", "st(1)");
        fp.io([&] { save(0xffae6u, 0x5cu, gp[3]); });
        load_fp(fp, 0xffaeau, slot(0x3cu));
        fp.io([&] { save(0xffaeeu, 0x24u, gp[7]); });
        multiply_fp(fp, 0xffaf2u, 0x3cu);
        fp.io([&] {
            save(0xffaf6u, 0x1cu, u(_mm_cvtss_f32(xmm[2])));
            save(0xffafcu, 0x34u, u(_mm_cvtss_f32(xmm[1])));
        });
        mark(fp, 0xffb02u);
        asm volatile("faddp %%st(0),%%st(1)" ::: "st", "st(1)");
        mark(fp, 0xffb04u);
        asm volatile("fsqrt" ::: "st");
        mark(fp, 0xffb06u);
        native_projectile_abi::spill_single(fp, state, 0xffb06u, slot(0x10u), false);
        mark(fp, 0xffb0au);
        asm volatile("fabs" ::: "st");
        load_fp(fp, 0xffb0cu, 0x46a0ecu);
        mark(fp, 0xffb12u);
        unsigned char carry, zero, parity;
        asm volatile("fcomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2"
            : "=qm"(carry), "=qm"(zero), "=qm"(parity) :: "cc", "st", "st(1)");
        flags.load(unsigned(carry) | (unsigned(parity) << 2u) | (unsigned(zero) << 6u));
        mark(fp, 0xffb14u);
        asm volatile("fstp %%st(0)" ::: "st");
    }
#endif

public:
    explicit Frame(WorldState &state) : state(state) {}

    void normalize() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        evaluate_length();
#else
        throw std::runtime_error("Original TU1.5 projectile incidence x87 backend unavailable");
#endif
        at(0xffb16u);
        if (!flags.cf && !flags.zf) {
            save(0xffb52u, 0x10u, u(_mm_cvtss_f32(xmm[1])));
            return;
        }
        at(0xffb18u); xmm[0] = xmm[2];
        xmm[0] = _mm_div_ss(xmm[0], scalar(0xffb1bu, 0x10u));
        at(0xffb21u); xmm[3] = xmm[0];
        xmm[3] = ordered_mul_ss(xmm[3], scalar(0xffb24u, 0x38u));
        save(0xffb2au, 0x38u, u(_mm_cvtss_f32(xmm[3])));
        xmm[3] = scalar(0xffb30u, 0x3cu);
        at(0xffb36u); xmm[3] = ordered_mul_ss(xmm[3], xmm[0]);
        save(0xffb3au, 0x3cu, u(_mm_cvtss_f32(xmm[3])));
        xmm[3] = scalar(0xffb40u, 0x40u);
        at(0xffb46u); xmm[3] = ordered_mul_ss(xmm[3], xmm[0]);
        save(0xffb4au, 0x40u, u(_mm_cvtss_f32(xmm[3])));
        at(0xffb50u);
    }
};
} // namespace detail

inline void normalize(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).normalize(); }

} // namespace halo2::native_projectile_incident_vector
