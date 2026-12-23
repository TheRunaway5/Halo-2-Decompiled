#pragma once
// Boundary adapter for Havok sphere-sphere penetration test, 2F9D70
// (native_tu15_collision_query_sphere_sphere_penetrating_systems.hpp).
// ABI: __cdecl(bodyA, bodyB, input, collector), RET 0.
#include "physics/collision/native_tu15_collision_query_sphere_sphere_penetrating_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_sphere_sphere_penetrating_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_sphere_sphere_penetrating;
using Outcome = logic::collision_query_sphere_sphere_penetrating::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_SPHERE_SPHERE_PENETRATING");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_SPHERE_SPHERE_PENETRATING");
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
inline VerifySummary &summary() { static VerifySummary v{"Collision query sphere-sphere penetrating"}; return v; }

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
        this->push(0x2f9d70u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x2f9d79u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f9d7fu, logic::globals::kProfilerLimit, 4), 4);
        this->push(0x2f9d85u, gp[esi]);
        this->push(0x2f9d86u, gp[edi]);
        if (!flags.cf) return false;
        this->store(0x2f9d89u, gp[ecx], 4, logic::globals::kProfilerTagBegin);
        const auto ts = this->rdtsc(0x2f9d8fu);
        gp[eax] = std::uint32_t(ts);
        gp[edx] = std::uint32_t(ts >> 32u);
        this->store(0x2f9d91u, gp[esp] + 0xcu, 4, gp[eax]);
        gp[eax] = this->read(0x2f9d95u, gp[esp] + 0xcu, 4);
        this->store(0x2f9d99u, gp[ecx] + 4u, 4, gp[eax]);
        gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
        this->store(0x2f9d9fu, logic::globals::kProfilerCursor, 4, gp[ecx]);
        return true;
    }

    bool test_spheres() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        gp[edx] = this->read(0x2f9da5u, gp[ebp] + 8u, 4);
        gp[eax] = this->read(0x2f9da8u, gp[edx] + 8u, 4);
        this->s.xmm[1] = this->read_vector(0x2f9dabu, gp[eax] + 0x50u);
        gp[esi] = this->read(0x2f9dafu, gp[ebp] + 0xcu, 4);
        gp[eax] = this->read(0x2f9db2u, gp[esi] + 8u, 4);
        this->s.xmm[0] = this->read_vector(0x2f9db5u, gp[eax] + 0x50u);
        gp[edi] = this->read(0x2f9db9u, gp[esi], 4);
        this->s.xmm[0] = _mm_sub_ps(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[0] = native_packed_sse::multiply(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[1] = _mm_shuffle_ps(this->s.xmm[1], this->s.xmm[0], 85);
        this->s.xmm[2] = this->s.xmm[0];
        gp[eax] = gp[esp] + 0xcu;
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[2] = _mm_shuffle_ps(this->s.xmm[2], this->s.xmm[0], 170);
        this->s.xmm[2] = _mm_add_ss(this->s.xmm[2], this->s.xmm[1]);
        this->store(0x2f9ddbu, gp[eax], 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])));
        gp[eax] = this->read(0x2f9ddfu, gp[edx], 4);
        fp.push(ext_f32(this->read(0x2f9de1u, gp[eax] + 0xcu, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2f9de4u, gp[edi] + 0xcu, 4)));
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
        fp.push(ext_f32(this->read(0x2f9debu, gp[esp] + 0xcu, 4)));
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
        gp[ecx] = this->read(0x2f9dfau, gp[ebp] + 0x14u, 4);
        gp[eax] = this->read(0x2f9dfdu, gp[ecx], 4);
        this->push(0x2f9dffu, gp[esi]);
        this->push(0x2f9e00u, gp[edx]);
        const auto vfn = this->read(0x2f9e01u, gp[eax] + logic::kVtableAddPairOff, 4);
        this->call_routed(route, 0x2f9e01u, 0x2f9e04u, vfn);
        gp[ecx] = this->read(0x2f9e04u, logic::globals::kProfilerCursor, 4);
    }

    bool profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool profiled = false;
        flags.minus(gp[ecx], this->read(0x2f9e0au, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            profiled = true;
            this->store(0x2f9e12u, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2f9e18u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f9e1au, gp[esp] + 0xcu, 4, gp[eax]);
            gp[edx] = this->read(0x2f9e1eu, gp[esp] + 0xcu, 4);
            this->store(0x2f9e22u, gp[ecx] + 4u, 4, gp[edx]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f9e28u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2f9e2eu);
        gp[esi] = this->pop(0x2f9e2fu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f9e32u);
        this->ret(0x2f9e33u, 0u);
        this->publish(0x2f9e33u);
        return profiled;
    }

    void run() {
        const auto outcome = logic::collision_query_sphere_sphere_penetrating::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f9d70u, 0x2f9e33u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_sphere_sphere_penetrating_detail
