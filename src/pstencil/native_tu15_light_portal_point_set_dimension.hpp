#pragma once
// Boundary adapter for 2D point-set dimensionality classifier, 242E70
// (native_tu15_light_portal_point_set_dimension_systems.hpp).
// ABI: custom register call (EDI=vec2[], BX=point count), returns AX=dim (-1..2), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_POINT_SET_DIMENSION=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_POINT_SET_DIMENSION=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_point_set_dimension_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_light_portal_point_set_dimension_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_point_set_dimension;
using Outcome = logic::light_portal_point_set_dimension::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_POINT_SET_DIMENSION");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_POINT_SET_DIMENSION");
    return v;
}
enum Branch : unsigned {
    empty_set,
    coincident_points,
    degenerate_zero_length_pair,
    collinear_points,
    noncollinear_points,
    branch_count,
};
static_assert(unsigned(Outcome::noncollinear_points) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal point set dimension"}; return v; }

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    void prologue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->s.xmm[5] = _mm_set_ss(as_f32(this->read(0x242e70u, logic::globals::kOneFloat, 4)));
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
        gp[edx] = flags.logic(0u, 4);
        this->push(0x242e83u, gp[esi]);
    }

    bool has_more_points() {
        this->flags.minus(this->gp[edx] & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        return this->flags.sf != this->flags.of;
    }

    int current_dimension_state() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = sign_extend16(gp[ecx]);
        flags.minus(gp[eax], 0xffffffffu, 4);
        if (flags.zf) return -1;
        flags.logic(gp[eax], 4);
        if (flags.zf) return 0;
        flags.minus(gp[eax], 1u, 4);
        if (flags.zf) return 1;
        return 2;
    }

    void record_anchor_point() {
        auto &gp = this->gp;
        gp[ecx] = sign_extend16(gp[edx]);
        gp[eax] = this->read(0x242f78u, gp[edi] + gp[ecx] * 8u, 4);
        gp[ecx] = this->read(0x242f7bu, 4u + gp[edi] + gp[ecx] * 8u, 4);
        this->store(0x242f7fu, 0xcu + gp[esp], 4, gp[ecx]);
        this->store(0x242f83u, 8u + gp[esp], 4, gp[eax]);
        gp[ecx] = this->flags.logic(0u, 4);
    }

    // Returns 0 = coincident (below eps), 1 = formed valid line, 2 = degenerate zero/NaN after eps
    int try_build_line_from_second_point() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        auto &xmm = this->s.xmm;

        fp.push(ext_f32(this->read(0x242edcu, 0xcu + gp[esp], 4)));
        fp.status &= ~0x200u;
        gp[eax] = sign_extend16(gp[edx]);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x242ee3u, 4u + gp[edi] + gp[eax] * 8u, 4)));
        gp[esi] = gp[edi] + gp[eax] * 8u;
        this->store(0x242eeau, 0x10u + gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x242eeeu, gp[esi], 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x242ef0u, 8u + gp[esp], 4)));
        this->store(0x242ef4u, 0x14u + gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x242ef8u, 0x14u + gp[esp], 4)));
        fp.push(ext_f32(this->read(0x242efcu, 0x10u + gp[esp], 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x242f00u, 0x10u + gp[esp], 4)));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        this->store(0x242f08u, 4u + gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(ext_f32(this->read(0x242f0eu, logic::globals::kEpsilonFloat, 4)));
        fp.status &= ~0x200u;
        this->s.flags = flags;
        this->s.compare_and_pop(fp.st(1));
        flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();

        if (!flags.cf && !flags.zf) {
            this->store(0x242f6du, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[4])));
            return 0;
        }
        xmm[3] = _mm_set_ss(as_f32(this->read(0x242f1au, 4u + gp[esp], 4)));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x242f20u, 0x14u + gp[esp], 4)));
        flags.scalar_compare(xmm[3], xmm[4], true);
        xmm[0] = xmm[5];
        xmm[0] = _mm_div_ss(xmm[0], xmm[3]);
        const std::uint32_t ah = (flags.bits() | 2u) & 0xffu;
        gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8u);
        flags.logic(ah & 0x44u, 1);
        xmm[1] = xmm[0];
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x242f37u, 0x10u + gp[esp], 4))));
        xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
        this->store(0x242f41u, 0x10u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        this->store(0x242f47u, 0x14u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[2])));
        if (!flags.pf) {
            this->store(0x242f6du, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[4])));
            return 2;
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x242f4fu, 4u + gp[esi], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x242f54u, gp[esi], 4))));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
        this->store(0x242f60u, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        gp[ecx] = 1u;
        return 1;
    }

    void test_point_off_line() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;

        fp.push(ext_f32(this->read(0x242ea6u, 0x14u + gp[esp], 4)));
        fp.status &= ~0x200u;
        gp[eax] = sign_extend16(gp[edx]);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x242eadu, 4u + gp[edi] + gp[eax] * 8u, 4)));
        gp[eax] = gp[edi] + gp[eax] * 8u;
        fp.push(ext_f32(this->read(0x242eb4u, 0x10u + gp[esp], 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x242eb8u, gp[eax], 4)));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x242ebcu, 0x18u + gp[esp], 4)));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(ext_f32(this->read(0x242ec2u, logic::globals::kEpsilonFloat, 4)));
        fp.status &= ~0x200u;
        this->s.flags = flags;
        this->s.compare_and_pop(fp.st(1));
        flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        if (flags.cf || flags.zf) {
            gp[ecx] = 2u;
        }
    }

    bool advance_and_continue() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->flags.minus(this->gp[ecx] & 0xffffu, 2u, 2);
        return this->flags.sf != this->flags.of;
    }

    int epilogue() {
        set_low_word(this->gp[eax], this->gp[ecx]);
        const int dim = int(std::int16_t(this->gp[eax] & 0xffffu));
        this->gp[esi] = this->pop(0x242f97u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameBytes, 4);
        return dim;
    }

    void run() {
        const auto outcome = logic::light_portal_point_set_dimension::classify(*this);
        this->reached(unsigned(outcome));
        this->ret(0x242f9bu, 0u);
        this->publish(0x242f9bu);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x242e70u, 0x242f9bu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_point_set_dimension_detail
