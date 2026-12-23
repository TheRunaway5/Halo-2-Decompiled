#pragma once
// Boundary adapter for near-plane portal 2D polygon containment, 1767A0
// (native_tu15_light_portal_near_plane_contains_systems.hpp).
// ABI: custom register + stdcall (EAX=context, [ESP+4]=portal_rec), RET 4.
// HALO2_REFERENCE_LIGHT_PORTAL_NEAR_PLANE_CONTAINS=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_NEAR_PLANE_CONTAINS=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_near_plane_contains_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_near_plane_contains_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_near_plane_contains;
using Outcome = logic::light_portal_near_plane_contains::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_NEAR_PLANE_CONTAINS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_NEAR_PLANE_CONTAINS");
    return v;
}
enum Branch : unsigned {
    empty_vertices,
    scalar_only_outside,
    scalar_only_inside,
    unrolled_exact_inside,
    unrolled_with_tail_outside,
    branch_count,
};
static_assert(unsigned(Outcome::unrolled_with_tail_outside) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal near plane contains"}; return v; }

template<class State, class Route, class PointInPolyFn>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    PointInPolyFn &point_in_poly_fn;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, PointInPolyFn &pf)
        : Port<State>(s, c, t, {}), route(r), point_in_poly_fn(pf) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    void project_view_origin_onto_plane() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x1767a6u, gp[ebx]);
        gp[ebx] = this->read(0x1767a7u, 0x428u + gp[esp], 4);
        this->push(0x1767aeu, gp[ebp]);
        this->push(0x1767afu, gp[esi]);
        gp[esi] = this->read(0x1767b0u, 4u + gp[ebx], 4);
        this->push(0x1767b3u, gp[edi]);
        gp[edi] = gp[eax];
        gp[eax] = this->read(0x1767b6u, 4u + gp[edi], 4);
        gp[ecx] = this->read(0x1767b9u, 0xcu + gp[eax], 4);
        gp[esi] = flags.shift(gp[esi], 4u, 4);
        gp[esi] = flags.plus(gp[esi], gp[ecx], 4);
        gp[eax] = gp[esi];
        this->call_routed(route, 0x1767c3u, 0x1767c8u, logic::globals::kDominantAxisTarget);

        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        gp[edx] = sign_extend16(gp[eax]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1767ceu, gp[esi] + gp[edx] * 4u, 4)));
        flags.scalar_compare(xmm[1], xmm[0], false);
        if (!flags.cf && !flags.zf) {
            gp[eax] = 1u;
        } else {
            gp[eax] = flags.logic(0u, 4);
        }
        flags.logic(gp[eax] & 0xffu, 1);
        gp[eax] = this->read(0x1767e3u, 8u + gp[edi], 4);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1767e6u, 0x68u + gp[eax], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1767ebu, 8u + gp[esi], 4))));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x1767f0u, 0x64u + gp[eax], 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1767f5u, 4u + gp[esi], 4))));
        xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x1767feu, 0x60u + gp[eax], 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x176803u, gp[esi], 4))));
        xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
        xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x17680bu, 0xcu + gp[esi], 4))));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);

        xmm[1] = _mm_set_ss(as_f32(this->read(0x176814u, gp[esi], 4)));
        gp[edi] = this->read(0x176818u, 0x1cu + gp[ebx], 4);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x17681fu, 0x60u + gp[eax], 4))));
        this->store(0x176824u, 0x1cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        set_low_byte(gp[ecx], !flags.zf ? 1u : 0u);
        xmm[1] = xmm[0];
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x176830u, 4u + gp[esi], 4))));
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x176835u, 0x64u + gp[eax], 4))));
        this->store(0x17683au, 0x20u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x176840u, 8u + gp[esi], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x176849u, 0x68u + gp[eax], 4))));

        gp[ecx] = gp[ecx] & 0xffu;
        gp[eax] = gp[ecx] + gp[edx] * 2u;
        gp[eax] = gp[eax] + gp[eax] * 2u;
        gp[eax] = flags.shift(gp[eax], 1u, 4);
        gp[esi] = sign_extend16(this->read(0x176859u, logic::globals::kProjectionAxisTable + gp[eax], 2));
        gp[edx] = sign_extend16(this->read(0x176860u, logic::globals::kProjectionAxisTable + 2u + gp[eax], 2));
        gp[esi] = flags.shift(gp[esi], 2u, 4);
        this->store(0x17686au, 0x24u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x176870u, 0x1cu + gp[esp] + gp[esi], 4)));
        gp[edx] = flags.shift(gp[edx], 2u, 4);
        this->store(0x176879u, 0x28u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x17687fu, 0x1cu + gp[esp] + gp[edx], 4)));
        gp[eax] = flags.logic(0u, 4);
        flags.minus(gp[edi], 4u, 4);
        this->store(0x17688au, 0x2cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
    }

    bool project_vertices_unrolled() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        if (flags.sf != flags.of) return false;
        gp[ecx] = this->read(0x176896u, 0x20u + gp[ebx], 4);
        gp[edi] = flags.plus(gp[edi], 0xfffffffcu, 4);
        gp[ebp] = flags.minus(gp[esi], gp[edx], 4);
        gp[edi] = flags.right(gp[edi], 2u, 4, false);
        gp[ebx] = gp[ecx] + gp[edx];
        gp[ecx] = 0x24u + gp[ecx] + gp[esi];
        gp[edi] = flags.increment(gp[edi], 4, false);
        this->store(0x1768abu, 0x14u + gp[esp], 4, gp[ebp]);
        gp[ebp] = gp[edi] * 4u;
        this->store(0x1768b6u, 0x10u + gp[esp], 4, gp[ecx]);
        gp[eax] = 0x3cu + gp[esp];
        gp[ecx] = 0xcu + gp[ebx];
        this->store(0x1768c1u, 0x18u + gp[esp], 4, gp[ebp]);
        do {
            gp[ebp] = this->read(0x1768c5u, 0x14u + gp[esp], 4);
            gp[ebp] = this->read(0x1768c9u, gp[ebx] + gp[ebp], 4);
            this->store(0x1768ccu, 0xfffffff4u + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768cfu, gp[ebx], 4);
            this->store(0x1768d1u, 0xfffffff8u + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768d4u, 0x14u + gp[esp], 4);
            gp[ebp] = this->read(0x1768d8u, gp[ecx] + gp[ebp], 4);
            this->store(0x1768dbu, 0xfffffffcu + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768deu, gp[ecx], 4);
            this->store(0x1768e0u, gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768e2u, 0x10u + gp[esp], 4);
            gp[ebp] = this->read(0x1768e6u, 0xfffffff4u + gp[ebp], 4);
            this->store(0x1768e9u, 4u + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768ecu, 0xcu + gp[ecx], 4);
            this->store(0x1768efu, 8u + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768f2u, 0x10u + gp[esp], 4);
            gp[ebp] = this->read(0x1768f6u, gp[ebp], 4);
            this->store(0x1768f9u, 0xcu + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x1768fcu, 0x18u + gp[ecx], 4);
            this->store(0x1768ffu, 0x10u + gp[eax], 4, gp[ebp]);
            gp[ebp] = this->read(0x176902u, 0x10u + gp[esp], 4);
            gp[ebp] = flags.plus(gp[ebp], 0x30u, 4);
            gp[ebx] = flags.plus(gp[ebx], 0x30u, 4);
            gp[ecx] = flags.plus(gp[ecx], 0x30u, 4);
            gp[eax] = flags.plus(gp[eax], 0x20u, 4);
            gp[edi] = flags.increment(gp[edi], 4, true);
            this->store(0x176913u, 0x10u + gp[esp], 4, gp[ebp]);
        } while (!flags.zf);
        gp[eax] = this->read(0x176919u, 0x18u + gp[esp], 4);
        gp[ebx] = this->read(0x17691du, 0x434u + gp[esp], 4);
        return true;
    }

    bool project_vertices_tail() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = this->read(0x176924u, 0x1cu + gp[ebx], 4);
        flags.minus(gp[eax], gp[edi], 4);
        if (flags.sf == flags.of) return false;
        gp[ebp] = this->read(0x17692bu, 0x20u + gp[ebx], 4);
        gp[ecx] = gp[eax] + gp[eax] * 2u;
        gp[ecx] = gp[ebp] + gp[ecx] * 4u;
        gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
        gp[esi] = flags.minus(gp[esi], gp[edx], 4);
        do {
            gp[edx] = this->read(0x176940u, gp[esi] + gp[ecx], 4);
            this->store(0x176943u, 0x30u + gp[esp] + gp[eax] * 8u, 4, gp[edx]);
            gp[edx] = this->read(0x176947u, gp[ecx], 4);
            this->store(0x176949u, 0x34u + gp[esp] + gp[eax] * 8u, 4, gp[edx]);
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
            flags.minus(gp[eax], gp[edi], 4);
        } while (flags.sf != flags.of);
        return true;
    }

    bool test_2d_containment_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = flags.logic(0u, 4);
        set_low_word(gp[eax], this->read(0x176957u, 0x1cu + gp[ebx], 2));
        this->push(0x17695bu, logic::kEpsilonBits);
        gp[ebx] = 0x2cu + gp[esp];
        gp[edx] = 0x34u + gp[esp];
        this->push(0x176968u, gp[eax]);
        this->call(0x176969u, 0x17696eu, logic::kPointInPolygon2dTarget, point_in_poly_fn);
        set_low_byte(gp[eax], flags.minus(0u, gp[eax] & 0xffu, 1));
        gp[edi] = this->pop(0x176970u);
        gp[esi] = this->pop(0x176971u);
        gp[ebp] = this->pop(0x176972u);
        gp[ebx] = this->pop(0x176973u);
        gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = flags.minus(0u, gp[eax], 4);
        const bool inside = gp[eax] != 0u;
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        return inside;
    }

    void run() {
        const auto outcome = logic::light_portal_near_plane_contains::test(*this);
        this->reached(unsigned(outcome));
        this->ret(0x17697eu, 4u);
        this->publish(0x17697eu);
    }
};

template<class State, class Reference, class Route, class PointInPolyFn>
inline bool bridge(State &s, Reference &&reference, Route &&route, PointInPolyFn &&point_in_poly_fn) {
    return run_owner(
        s, 0x1767a0u, 0x17697eu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>, std::decay_t<PointInPolyFn>>{
                v, c, t, route, point_in_poly_fn};
        });
}
} // namespace halo2::native_light_portal_near_plane_contains_detail
