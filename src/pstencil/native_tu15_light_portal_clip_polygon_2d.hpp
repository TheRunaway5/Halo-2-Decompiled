#pragma once
// Boundary adapter for Sutherland-Hodgman 2D polygon clipper, 2435A0
// (native_tu15_light_portal_clip_polygon_2d_systems.hpp).
// ABI: custom register + stdcall (DX=subj_count, ECX=subj_verts, 5 stack args), RET 20.
// HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON_2D=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_2D=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_clip_polygon_2d_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_light_portal_clip_polygon_2d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_clip_polygon_2d;
using Outcome = logic::light_portal_clip_polygon_2d::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON_2D");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_2D");
    return v;
}
enum Branch : unsigned {
    empty_clip_poly,
    empty_subject_poly,
    clipped_normal,
    clipped_with_degenerate_edge,
    aborted_sentinel,
    branch_count,
};
static_assert(unsigned(Outcome::aborted_sentinel) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal clip polygon 2D"}; return v; }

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

template<class State, class Route, class HalfPlaneFn>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    HalfPlaneFn &halfplane_fn;
    std::uint32_t ret_pc = 0x243704u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, HalfPlaneFn &hp)
        : Port<State>(s, c, t, {}), route(r), halfplane_fn(hp) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool prologue_and_check_clip_count() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = logic::kFrameBytes;
        this->call_routed(route, 0x2435a5u, 0x2435aau, logic::globals::kChkstkTarget);
        this->push(0x2435aau, gp[ebx]);
        this->push(0x2435abu, gp[ebp]);
        this->push(0x2435acu, gp[esi]);
        this->push(0x2435adu, gp[edi]);
        gp[edi] = this->read(0x2435aeu, 0x2028u + gp[esp], 4);
        gp[ebx] = flags.logic(0u, 4);
        flags.logic(gp[edi] & 0xffffu, 2);
        gp[esi] = gp[ecx];
        this->store(0x2435bcu, 0x1cu + gp[esp], 4, gp[ebx]);
        if (flags.zf || (flags.sf != flags.of)) return false;
        this->s.xmm[7] = _mm_xor_ps(this->s.xmm[7], this->s.xmm[7]);
        return true;
    }

    void reload_clip_count() {
        this->gp[edi] = this->read(0x2435cbu, 0x2028u + this->gp[esp], 4);
    }

    bool check_subject_count() {
        this->flags.logic(this->gp[edx] & 0xffffu, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void select_edge_and_output_buffer() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        flags.logic(gp[ebx] & 0xffffu, 2);
        gp[eax] = 0xffffffffu + gp[ebx];
        if (flags.zf) {
            gp[eax] = 0xffffffffu + gp[edi];
        }
        gp[edi] = sign_extend16(gp[edi]);
        gp[ecx] = sign_extend16(gp[ebx]);
        gp[edi] = flags.increment(gp[edi], 4, true);
        flags.minus(gp[ecx], gp[edi], 4);
        if (flags.zf) {
            gp[ebp] = this->read(0x2435f1u, 0x2034u + gp[esp], 4);
        } else {
            gp[edi] = flags.logic(gp[ecx] & 1u, 4);
            gp[edi] = flags.shift(gp[edi], 0xcu, 4);
            gp[ebp] = 0x24u + gp[esp] + gp[edi];
        }
    }

    bool build_edge_halfplane() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        auto &xmm = this->s.xmm;

        gp[edi] = this->read(0x243606u, 0x202cu + gp[esp], 4);
        gp[eax] = sign_extend16(gp[eax]);
        fp.push(ext_f32(this->read(0x243610u, 4u + gp[edi] + gp[eax] * 8u, 4)));
        fp.status &= ~0x200u;
        gp[eax] = gp[edi] + gp[eax] * 8u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243617u, 4u + gp[edi] + gp[ecx] * 8u, 4)));
        this->store(0x24361bu, 0x10u + gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x24361fu, gp[edi] + gp[ecx] * 8u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243622u, gp[eax], 4)));
        this->store(0x243624u, 0x14u + gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x243628u, 0x14u + gp[esp], 4)));
        fp.push(ext_f32(this->read(0x24362cu, 0x10u + gp[esp], 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x243630u, 0x10u + gp[esp], 4)));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        this->store(0x243638u, 0x20u + gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(ext_f32(this->read(0x24363eu, logic::globals::kEpsilonFloat, 4)));
        fp.status &= ~0x200u;
        this->s.flags = flags;
        this->s.compare_and_pop(fp.st(1));
        flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        if (!flags.cf && !flags.zf) return false;

        xmm[2] = _mm_set_ss(as_f32(this->read(0x24364au, 0x20u + gp[esp], 4)));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x243650u, logic::globals::kOneFloat, 4)));
        flags.scalar_compare(xmm[2], xmm[7], true);
        xmm[0] = _mm_div_ss(xmm[0], xmm[2]);
        const std::uint32_t ah = (flags.bits() | 2u) & 0xffu;
        gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8u);
        flags.logic(ah & 0x44u, 1);
        xmm[1] = xmm[0];
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x243666u, 0x10u + gp[esp], 4))));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x24366cu, 0x14u + gp[esp], 4))));
        this->store(0x243672u, 0x10u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        this->store(0x243678u, 0x14u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        return flags.pf;
    }

    bool clip_against_halfplane_aborted() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x243680u, gp[edi] + gp[ecx] * 8u, 4))));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x243685u, 4u + gp[edi] + gp[ecx] * 8u, 4)));
        gp[ecx] = this->read(0x24368bu, 0x2030u + gp[esp], 4);
        this->push(0x243692u, gp[ebp]);
        xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x24369bu, 0x203cu + gp[esp], 4)));
        this->push(0x2436a4u, gp[ecx]);
        gp[ebx] = 0x18u + gp[esp];
        gp[ecx] = gp[esi];
        gp[eax] = gp[edx];
        this->store(0x2436adu, 0x20u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[2])));
        this->call(0x2436b3u, 0x2436b8u, logic::kClipHalfPlaneTarget, halfplane_fn);
        gp[edx] = gp[eax];
        flags.minus(gp[edx] & 0xffffu, 0xffffu, 2);
        if (flags.zf) return true;
        gp[ebx] = this->read(0x2436c0u, 0x1cu + gp[esp], 4);
        return false;
    }

    void copy_unchanged_to_output() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = sign_extend16(gp[edx]);
        gp[ecx] = flags.shift(gp[ecx], 3u, 4);
        gp[eax] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        gp[edi] = gp[ebp];
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x2436d3u, gp[esi], 4);
            this->store(0x2436d3u, gp[edi], 4, x);
            gp[esi] += d4;
            gp[edi] += d4;
            --gp[ecx];
        }
        gp[ecx] = flags.logic(gp[eax] & 3u, 4);
        this->store(0x2436dau, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(this->s.xmm[7])));
        const std::uint32_t d1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x2436e0u, gp[esi], 1);
            this->store(0x2436e0u, gp[edi], 1, x);
            gp[esi] += d1;
            gp[edi] += d1;
            --gp[ecx];
        }
    }

    bool advance_clip_edge() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ebx] = flags.increment(gp[ebx], 4, false);
        flags.minus(gp[ebx] & 0xffffu, this->read(0x2436e3u, 0x2028u + gp[esp], 2), 2);
        gp[esi] = gp[ebp];
        this->store(0x2436edu, 0x1cu + gp[esp], 4, gp[ebx]);
        return flags.sf != flags.of;
    }

    void epilogue_normal() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2436f7u);
        gp[esi] = this->pop(0x2436f8u);
        gp[ebp] = this->pop(0x2436f9u);
        set_low_word(gp[eax], gp[edx]);
        gp[ebx] = this->pop(0x2436fdu);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x243704u;
    }

    void epilogue_abort() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x243707u);
        gp[esi] = this->pop(0x243708u);
        gp[ebp] = this->pop(0x243709u);
        set_low_word(gp[eax], this->flags.logic((gp[eax] & 0xffffu) | 0xffffu, 2));
        gp[ebx] = this->pop(0x24370eu);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x243715u;
    }

    void run() {
        const auto outcome = logic::light_portal_clip_polygon_2d::clip(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 20u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Route, class HalfPlaneFn>
inline bool bridge(State &s, Reference &&reference, Route &&route, HalfPlaneFn &&halfplane_fn) {
    return run_owner(
        s, 0x2435a0u, 0x243715u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>, std::decay_t<HalfPlaneFn>>{v, c, t, route, halfplane_fn};
        });
}
} // namespace halo2::native_light_portal_clip_polygon_2d_detail
