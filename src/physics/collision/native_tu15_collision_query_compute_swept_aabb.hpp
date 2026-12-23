#pragma once
// Boundary adapter for Havok swept AABB computation, 2F3190
// (native_tu15_collision_query_compute_swept_aabb_systems.hpp).
// ABI: __cdecl(bodyA, bodyB, input, outAabb), RET 0.
#include "physics/collision/native_tu15_collision_query_compute_swept_aabb_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_compute_swept_aabb_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_compute_swept_aabb;
using Outcome = logic::collision_query_compute_swept_aabb::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_COMPUTE_SWEPT_AABB");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_COMPUTE_SWEPT_AABB");
    return v;
}
enum Branch : unsigned {
    computed,
    branch_count,
};
static_assert(unsigned(Outcome::computed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query compute swept AABB"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void compute_and_expand_aabb() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2f3190u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x2f3199u, gp[ebx]);
        this->push(0x2f319au, gp[esi]);
        gp[esi] = this->read(0x2f319bu, gp[ebp] + 8u, 4);
        gp[eax] = this->read(0x2f319eu, gp[esi] + 8u, 4);
        this->push(0x2f31a1u, gp[edi]);
        gp[edi] = this->read(0x2f31a2u, gp[ebp] + 0xcu, 4);
        gp[ecx] = this->read(0x2f31a5u, gp[edi] + 8u, 4);
        gp[eax] = flags.plus(gp[eax], 0x20u, 4);
        gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
        this->push(0x2f31aeu, gp[eax]);
        this->push(0x2f31afu, gp[ecx]);
        gp[ecx] = gp[esp] + 0x28u;
        this->call_routed(route, 0x2f31b4u, 0x2f31b9u, logic::globals::kMulInverseTransformTarget);
        gp[ecx] = this->read(0x2f31b9u, gp[esi], 4);
        gp[esi] = this->read(0x2f31bbu, gp[ebp] + 0x14u, 4);
        gp[ebx] = this->read(0x2f31beu, gp[ebp] + 0x10u, 4);
        gp[eax] = this->read(0x2f31c1u, gp[ebx] + 8u, 4);
        gp[edx] = this->read(0x2f31c4u, gp[ecx], 4);
        this->push(0x2f31c6u, gp[esi]);
        this->push(0x2f31c7u, gp[eax]);
        gp[eax] = gp[esp] + 0x28u;
        this->push(0x2f31ccu, gp[eax]);
        const auto get_aabb_fn = this->read(0x2f31cdu, gp[edx] + logic::kVtableGetAabbOff, 4);
        this->call_routed(route, 0x2f31cdu, 0x2f31d0u, get_aabb_fn);
        gp[ecx] = this->read(0x2f31d0u, gp[edi] + 8u, 4);
        gp[ebx] = flags.plus(gp[ebx], 0x10u, 4);
        gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
        this->push(0x2f31d9u, gp[ebx]);
        this->push(0x2f31dau, gp[ecx]);
        gp[ecx] = gp[esp] + 0x18u;
        this->call_routed(route, 0x2f31dfu, 0x2f31e4u, logic::globals::kRotateInverseVectorTarget);
        this->s.xmm[1] = this->read_vector(0x2f31e4u, gp[esp] + 0x10u);
        this->s.xmm[3] = this->read_vector(0x2f31e9u, gp[esi]);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[2] = _mm_min_ps(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[3] = native_packed_sse::add(this->s.xmm[3], this->s.xmm[2]);
        this->store_vector(0x2f31f8u, gp[esi], this->s.xmm[3]);
        this->s.xmm[0] = _mm_max_ps(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = this->read_vector(0x2f31feu, gp[esi] + 0x10u);
        gp[edi] = this->pop(0x2f3202u);
        this->s.xmm[1] = native_packed_sse::add(this->s.xmm[1], this->s.xmm[0]);
        this->store_vector(0x2f3206u, gp[esi] + 0x10u, this->s.xmm[1]);
        gp[esi] = this->pop(0x2f320au);
        gp[ebx] = this->pop(0x2f320bu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f320eu);
        this->ret(0x2f320fu, 0u);
        this->publish(0x2f320fu);
    }

    void run() {
        const auto outcome = logic::collision_query_compute_swept_aabb::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f3190u, 0x2f320fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_compute_swept_aabb_detail
