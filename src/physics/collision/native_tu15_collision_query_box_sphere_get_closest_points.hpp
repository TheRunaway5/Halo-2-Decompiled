#pragma once
// Boundary adapter for Havok box-sphere getClosestPoints, 2FC150.
// ABI: __cdecl(bodySphere, bodyBox, input, collector), RET 0.
#include "physics/collision/native_tu15_collision_query_box_sphere_get_closest_points_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_collision_query_box_sphere_get_closest_points_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_box_sphere_get_closest_points;
using Outcome = logic::collision_query_box_sphere_get_closest_points::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BOX_SPHERE_GET_CLOSEST_POINTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BOX_SPHERE_GET_CLOSEST_POINTS");
    return v;
}
enum Branch : unsigned {
    exterior_beyond_tolerance,
    exterior_within_tolerance,
    interior_x_axis,
    interior_y_axis,
    interior_z_axis,
    branch_count,
};
static_assert(unsigned(Outcome::interior_z_axis) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query box-sphere getClosestPoints"}; return v; }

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
inline std::uint32_t reciprocal_sqrt_estimate(State &s, std::uint32_t input) {
    if (!s.services.reciprocal_sqrt)
        throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
}

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }

    void prologue_and_transform_sphere() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2fc150u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x2fc159u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2fc15fu, logic::globals::kProfilerLimit, 4), 4);
        this->push(0x2fc165u, gp[ebx]);
        this->push(0x2fc166u, gp[esi]);
        this->push(0x2fc167u, gp[edi]);
        if (flags.cf) {
            this->store(0x2fc16au, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2fc170u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fc172u, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[eax] = this->read(0x2fc176u, gp[esp] + 0x1cu, 4);
            this->store(0x2fc17au, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fc180u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[ebx] = this->read(0x2fc186u, gp[ebp] + 8u, 4);
        gp[esi] = this->read(0x2fc189u, gp[ebp] + 0xcu, 4);
        gp[edi] = this->read(0x2fc18cu, gp[ebx] + 8u, 4);
        gp[ecx] = this->read(0x2fc18fu, gp[esi] + 8u, 4);
        gp[edi] = flags.plus(gp[edi], 0x50u, 4);
        gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
        this->push(0x2fc198u, gp[edi]);
        this->push(0x2fc199u, gp[ecx]);
        gp[ecx] = gp[esp] + 0x38u;
        this->store(0x2fc19eu, gp[esp] + 0x68u, 4, gp[ebx]);
        this->store(0x2fc1a2u, gp[esp] + 0x6cu, 4, gp[esi]);
        this->call_routed(route, 0x2fc1a6u, 0x2fc1abu, logic::kInverseTransformPointTarget);
    }

    bool is_exterior() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[1] = this->read_vector(0x2fc1abu, logic::globals::kAbsMask);
        xmm[3] = this->read_vector(0x2fc1b2u, gp[esp] + 0x30u);
        gp[ecx] = this->read(0x2fc1b7u, gp[esi], 4);
        gp[ebx] = this->read(0x2fc1b9u, gp[ebx], 4);
        xmm[0] = xmm[3];
        xmm[0] = _mm_and_ps(xmm[0], xmm[1]);
        xmm[1] = this->read_vector(0x2fc1c1u, gp[ecx] + 0x10u);
        xmm[2] = xmm[0];
        xmm[2] = _mm_min_ps(xmm[2], xmm[1]);
        xmm[2] = _mm_sub_ps(xmm[2], xmm[0]);
        gp[edx] = std::uint32_t(_mm_movemask_ps(xmm[2]));
        flags.logic((gp[edx] & 0xffu) & 0x7u, 1);
        this->store_vector(0x2fc1d4u, gp[esp] + 0x20u, xmm[0]);
        return !flags.zf;
    }

    bool compute_exterior_normal_and_check_tolerance() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x2fc1dfu, gp[ecx] + 0xcu, 4)));
        fp.status &= ~0x200u;
        gp[ecx] = this->read(0x2fc1e2u, gp[ebp] + 0x10u, 4);
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2fc1e5u, gp[ebx] + 0xcu, 4)));
        xmm[0] = xmm[2];
        xmm[0] = native_packed_sse::multiply(xmm[0], xmm[2]);
        xmm[1] = xmm[0];
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[0], 85);
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[4] = xmm[0];
        xmm[4] = _mm_shuffle_ps(xmm[4], xmm[0], 170);
        xmm[0] = xmm[4];
        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
        this->store_vector(0x2fc207u, gp[esp] + 0x20u, xmm[0]);
        const auto est = reciprocal_sqrt_estimate(this->s, as_u32(_mm_cvtss_f32(xmm[0])));
        xmm[1] = _mm_move_ss(xmm[1], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        this->store(0x2fc210u, gp[esp] + 0x20u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = this->read_vector(0x2fc216u, gp[esp] + 0x20u);
        xmm[4] = xmm[0];
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        this->store(0x2fc226u, gp[esp] + 0x1cu, 4, logic::kThreeBits);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x2fc22eu, gp[esp] + 0x1cu, 4)));
        xmm[5] = _mm_sub_ss(xmm[5], xmm[4]);
        this->store(0x2fc238u, gp[esp] + 0x1cu, 4, logic::kHalfBits);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x2fc240u, gp[esp] + 0x1cu, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[1] = xmm[4];
        xmm[1] = _mm_mul_ss(xmm[1], xmm[5]);
        gp[eax] = gp[esp] + 0x1cu;
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[1], 0);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        this->store(0x2fc25du, gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        fp.st(0) = physics_step_detail::sub(ext_f32(this->read(0x2fc261u, gp[esp] + 0x1cu, 4)), fp.st(0));
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2fc267u, gp[ecx] + 8u, 4)), 1);
        gp[eax] = (gp[eax] & 0xffff0000u) | (fp.word() & 0xffffu);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        if (flags.zf) return false;
        xmm[0] = this->read_vector(0x2fc275u, logic::globals::kSignMask);
        gp[esi] = this->read(0x2fc27cu, gp[esi] + 8u, 4);
        xmm[4] = this->read_vector(0x2fc27fu, logic::globals::kSignMask);
        xmm[3] = _mm_and_ps(xmm[3], xmm[0]);
        xmm[1] = native_packed_sse::multiply(xmm[1], xmm[2]);
        xmm[2] = this->read_vector(0x2fc28cu, gp[esi] + 0x40u);
        xmm[1] = _mm_xor_ps(xmm[1], xmm[3]);
        xmm[3] = this->read_vector(0x2fc293u, gp[esi] + 0x30u);
        xmm[0] = xmm[1];
        xmm[0] = _mm_xor_ps(xmm[0], xmm[4]);
        xmm[1] = xmm[0];
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[0], 170);
        gp[esi] = flags.plus(gp[esi], 0x20u, 4);
        xmm[2] = native_packed_sse::multiply(xmm[2], xmm[1]);
        xmm[1] = xmm[0];
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[0], 85);
        xmm[3] = native_packed_sse::multiply(xmm[3], xmm[1]);
        xmm[1] = xmm[0];
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[0], 0);
        xmm[0] = this->read_vector(0x2fc2bbu, gp[esi]);
        xmm[0] = native_packed_sse::multiply(xmm[0], xmm[1]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[3]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[2]);
        this->store_vector(0x2fc2c7u, gp[esp] + 0x50u, xmm[0]);
        return true;
    }

    unsigned compute_interior_normal() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x2fc2d1u, gp[esp] + 0x20u, 4)));
        fp.status &= ~0x200u;
        gp[edx] = this->read(0x2fc2d5u, gp[esi] + 8u, 4);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc2d8u, gp[ecx] + 0x10u, 4)));
        this->store(0x2fc2dbu, gp[esp] + 0x18u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        fp.push(ext_f32(this->read(0x2fc2dfu, gp[esp] + 0x24u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc2e3u, gp[ecx] + 0x14u, 4)));
        this->store(0x2fc2e6u, gp[esp] + 0x1cu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        fp.push(ext_f32(this->read(0x2fc2eau, gp[esp] + 0x28u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc2eeu, gp[ecx] + 0x18u, 4)));
        fp.push(ext_f32(this->read(0x2fc2f1u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2fc2f5u, gp[esp] + 0x1cu, 4)), 1);
        gp[eax] = (gp[eax] & 0xffff0000u) | (fp.word() & 0xffffu);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        unsigned axis = 2u;
        if (flags.zf) {
            fp.push(ext_f32(this->read(0x2fc300u, gp[esp] + 0x18u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 1);
            gp[eax] = (gp[eax] & 0xffff0000u) | (fp.word() & 0xffffu);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                xmm[0] = this->read_vector(0x2fc30du, gp[edx] + 0x20u);
                fp.status &= ~0x200u;
                fp.pop();
                fp.push(ext_f32(this->read(0x2fc313u, gp[esp] + 0x18u, 4)));
                fp.status &= ~0x200u;
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                axis = 0u;
            } else {
                xmm[0] = this->read_vector(0x2fc339u, gp[edx] + 0x40u);
                gp[eax] = 2u;
                axis = 2u;
            }
        } else {
            fp.push(ext_f32(this->read(0x2fc31bu, gp[esp] + 0x1cu, 4)));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 1);
            gp[eax] = (gp[eax] & 0xffff0000u) | (fp.word() & 0xffffu);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                xmm[0] = this->read_vector(0x2fc328u, gp[edx] + 0x30u);
                fp.status &= ~0x200u;
                fp.pop();
                fp.push(ext_f32(this->read(0x2fc32eu, gp[esp] + 0x1cu, 4)));
                fp.status &= ~0x200u;
                gp[eax] = 1u;
                axis = 1u;
            } else {
                xmm[0] = this->read_vector(0x2fc339u, gp[edx] + 0x40u);
                gp[eax] = 2u;
                axis = 2u;
            }
        }
        fp.push(ext_f32(this->read(0x2fc342u, 0x30u + gp[esp] + gp[eax] * 4u, 4)));
        fp.status &= ~0x200u;
        this->store_vector(0x2fc346u, gp[esp] + 0x50u, xmm[0]);
        fp.comparison(ext_f32(this->read(0x2fc34bu, logic::globals::kZeroFloat, 4)), 1);
        gp[eax] = (gp[eax] & 0xffff0000u) | (fp.word() & 0xffffu);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x5u, 1);
        if (!flags.pf) {
            xmm[1] = this->read_vector(0x2fc358u, logic::globals::kSignMask);
            xmm[0] = _mm_xor_ps(xmm[0], xmm[1]);
            this->store_vector(0x2fc362u, gp[esp] + 0x50u, xmm[0]);
        }
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc367u, gp[ecx] + 0xcu, 4)));
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc36au, gp[ebx] + 0xcu, 4)));
        return axis;
    }

    void emit_contact_point() {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        gp[ecx] = this->read(0x2fc36du, gp[ebp] + 0x14u, 4);
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        gp[eax] = this->read(0x2fc372u, gp[ecx], 4);
        fp.st(0) = -fp.st(0);
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc376u, gp[ebx] + 0xcu, 4)));
        gp[edx] = gp[esp] + 0x40u;
        this->push(0x2fc37du, gp[edx]);
        this->store(0x2fc37eu, gp[esp] + 0x20u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        xmm[1] = _mm_set_ss(as_f32(this->read(0x2fc382u, gp[esp] + 0x20u, 4)));
        xmm[2] = xmm[1];
        xmm[2] = _mm_shuffle_ps(xmm[2], xmm[1], 0);
        xmm[2] = native_packed_sse::multiply(xmm[2], xmm[0]);
        xmm[0] = this->read_vector(0x2fc392u, gp[edi]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[2]);
        this->store_vector(0x2fc398u, gp[esp] + 0x44u, xmm[0]);
        this->store(0x2fc39du, gp[esp] + 0x50u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        const auto add_pt = this->read(0x2fc3a1u, gp[eax] + logic::kVtableAddPointOff, 4);
        this->call_routed(route, 0x2fc3a1u, 0x2fc3a4u, add_pt);
    }

    void discard_exterior_distance() {
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
    }

    void profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2fc3a8u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2fc3aeu, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            this->store(0x2fc3b6u, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2fc3bcu);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fc3beu, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[eax] = this->read(0x2fc3c2u, gp[esp] + 0x1cu, 4);
            this->store(0x2fc3c6u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fc3ccu, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2fc3d2u);
        gp[esi] = this->pop(0x2fc3d3u);
        gp[ebx] = this->pop(0x2fc3d4u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2fc3d7u);
        this->ret(0x2fc3d8u, 0u);
        this->publish(0x2fc3d8u);
    }

    void run() {
        const auto outcome = logic::collision_query_box_sphere_get_closest_points::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2fc150u, 0x2fc3d8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_box_sphere_get_closest_points_detail
