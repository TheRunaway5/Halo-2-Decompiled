#pragma once
// Boundary adapter for Havok box-sphere penetration test, 2FC3E0.
// ABI: __cdecl(bodySphere, bodyBox, input, collector), RET 0.
#include "physics/collision/native_tu15_collision_query_box_sphere_penetrating_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_box_sphere_penetrating_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_box_sphere_penetrating;
using Outcome = logic::collision_query_box_sphere_penetrating::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BOX_SPHERE_PENETRATING");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BOX_SPHERE_PENETRATING");
    return v;
}
enum Branch : unsigned {
    separated_unprofiled,
    separated_profiled,
    penetrating_unprofiled,
    penetrating_profiled,
    branch_count,
};
static_assert(unsigned(Outcome::penetrating_profiled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query box-sphere penetrating"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static long double ext_f32(std::uint32_t bits) {
        return static_cast<long double>(std::bit_cast<float>(bits));
    }

    bool prologue_and_profile_begin() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2fc3e0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x2fc3e9u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2fc3efu, logic::globals::kProfilerLimit, 4), 4);
        this->push(0x2fc3f5u, gp[ebx]);
        this->push(0x2fc3f6u, gp[esi]);
        this->push(0x2fc3f7u, gp[edi]);
        if (!flags.cf) return false;
        this->store(0x2fc3fau, gp[ecx], 4, logic::globals::kProfilerTagBegin);
        const auto ts = this->rdtsc(0x2fc400u);
        gp[eax] = std::uint32_t(ts);
        gp[edx] = std::uint32_t(ts >> 32u);
        this->store(0x2fc402u, gp[esp] + 0x18u, 4, gp[eax]);
        gp[eax] = this->read(0x2fc406u, gp[esp] + 0x18u, 4);
        this->store(0x2fc40au, gp[ecx] + 4u, 4, gp[eax]);
        gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
        this->store(0x2fc410u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        return true;
    }

    bool test_box_sphere() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        auto &xmm = this->s.xmm;
        gp[eax] = this->read(0x2fc416u, gp[ebp] + 8u, 4);
        gp[edi] = this->read(0x2fc419u, gp[ebp] + 0xcu, 4);
        gp[esi] = this->read(0x2fc41cu, gp[eax] + 8u, 4);
        gp[ecx] = this->read(0x2fc41fu, gp[eax], 4);
        gp[edx] = this->read(0x2fc421u, gp[edi] + 8u, 4);
        gp[ebx] = this->read(0x2fc424u, gp[edi], 4);
        gp[esi] = flags.plus(gp[esi], 0x50u, 4);
        this->push(0x2fc429u, gp[esi]);
        gp[edx] = flags.plus(gp[edx], 0x20u, 4);
        this->store(0x2fc42du, gp[esp] + 0x1cu, 4, gp[ecx]);
        this->push(0x2fc431u, gp[edx]);
        gp[ecx] = gp[esp] + 0x28u;
        this->call_routed(route, 0x2fc436u, 0x2fc43bu, logic::kInverseTransformPointTarget);
        fp.push(ext_f32(this->read(0x2fc43bu, gp[ebx] + 0xcu, 4)));
        fp.status &= ~0x200u;
        xmm[0] = this->read_vector(0x2fc43eu, gp[esp] + 0x20u);
        xmm[1] = this->read_vector(0x2fc443u, logic::globals::kSignMask);
        xmm[3] = this->read_vector(0x2fc44au, logic::globals::kAbsMask);
        gp[eax] = this->read(0x2fc451u, gp[edi] + 8u, 4);
        xmm[4] = this->read_vector(0x2fc454u, gp[eax] + 0x40u);
        gp[ecx] = this->read(0x2fc458u, gp[esp] + 0x18u, 4);
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2fc45cu, gp[ecx] + 0xcu, 4)));
        xmm[2] = xmm[0];
        xmm[2] = _mm_and_ps(xmm[2], xmm[1]);
        xmm[1] = this->read_vector(0x2fc465u, gp[ebx] + 0x10u);
        xmm[0] = _mm_and_ps(xmm[0], xmm[3]);
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        xmm[0] = _mm_min_ps(xmm[0], xmm[1]);
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
        xmm[1] = this->read_vector(0x2fc473u, gp[esi]);
        xmm[0] = _mm_xor_ps(xmm[0], xmm[2]);
        xmm[2] = this->read_vector(0x2fc479u, gp[eax] + 0x50u);
        gp[eax] = flags.plus(gp[eax], 0x20u, 4);
        xmm[3] = xmm[0];
        xmm[3] = _mm_shuffle_ps(xmm[3], xmm[0], 170);
        xmm[4] = native_packed_sse::multiply(xmm[4], xmm[3]);
        xmm[3] = this->read_vector(0x2fc48au, gp[eax] + 0x10u);
        xmm[4] = native_packed_sse::add(xmm[4], xmm[2]);
        xmm[2] = xmm[0];
        xmm[2] = _mm_shuffle_ps(xmm[2], xmm[0], 85);
        xmm[3] = native_packed_sse::multiply(xmm[3], xmm[2]);
        xmm[2] = xmm[0];
        xmm[2] = _mm_shuffle_ps(xmm[2], xmm[0], 0);
        xmm[0] = this->read_vector(0x2fc4a2u, gp[eax]);
        xmm[0] = native_packed_sse::multiply(xmm[0], xmm[2]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[3]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[4]);
        xmm[0] = _mm_sub_ps(xmm[0], xmm[1]);
        xmm[0] = native_packed_sse::multiply(xmm[0], xmm[0]);
        xmm[1] = xmm[0];
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[0], 85);
        xmm[2] = xmm[0];
        gp[eax] = gp[esp] + 0x1cu;
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[2] = _mm_shuffle_ps(xmm[2], xmm[0], 170);
        xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
        this->store(0x2fc4ceu, gp[eax], 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[2])));
        fp.push(ext_f32(this->read(0x2fc4d2u, gp[esp] + 0x1cu, 4)));
        fp.status &= ~0x200u;
        fp.comparison(fp.st(1), 2);
        gp[eax] = (gp[eax] & 0xffff0000u) | (fp.word() & 0xffffu);
        fp.status &= ~0x200u;
        fp.pop();
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x5u, 1);
        return !flags.pf;
    }

    void report_penetration() {
        auto &gp = this->gp;
        gp[ecx] = this->read(0x2fc4e1u, gp[ebp] + 0x14u, 4);
        gp[eax] = this->read(0x2fc4e4u, gp[ebp] + 8u, 4);
        gp[edx] = this->read(0x2fc4e7u, gp[ecx], 4);
        this->push(0x2fc4e9u, gp[edi]);
        this->push(0x2fc4eau, gp[eax]);
        const auto vfn = this->read(0x2fc4ebu, gp[edx] + logic::kVtableAddPairOff, 4);
        this->call_routed(route, 0x2fc4ebu, 0x2fc4eeu, vfn);
    }

    bool profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool prof = false;
        gp[ecx] = this->read(0x2fc4eeu, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2fc4f4u, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            prof = true;
            this->store(0x2fc4fcu, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2fc502u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fc504u, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[edx] = this->read(0x2fc508u, gp[esp] + 0x1cu, 4);
            this->store(0x2fc50cu, gp[ecx] + 4u, 4, gp[edx]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fc512u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2fc518u);
        gp[esi] = this->pop(0x2fc519u);
        gp[ebx] = this->pop(0x2fc51au);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2fc51du);
        this->ret(0x2fc51eu, 0u);
        this->publish(0x2fc51eu);
        return prof;
    }

    void run() {
        const auto outcome = logic::collision_query_box_sphere_penetrating::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2fc3e0u, 0x2fc51eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_box_sphere_penetrating_detail
