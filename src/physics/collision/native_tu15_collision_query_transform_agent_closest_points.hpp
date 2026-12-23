#pragma once
// Boundary adapter for Havok transform-agent closest-points forwarder, 2F6CA0
// (native_tu15_collision_query_transform_agent_closest_points_systems.hpp).
// ABI: __thiscall(this=ECX, bodyA, bodyB, input, output), RET 16.
#include "physics/collision/native_tu15_collision_query_transform_agent_closest_points_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_transform_agent_closest_points_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_transform_agent_closest_points;
using Outcome = logic::collision_query_transform_agent_closest_points::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_TRANSFORM_AGENT_CLOSEST_POINTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_TRANSFORM_AGENT_CLOSEST_POINTS");
    return v;
}
enum Branch : unsigned {
    forwarded,
    branch_count,
};
static_assert(unsigned(Outcome::forwarded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query transform agent closest points"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void compose_transform_and_forward() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2f6ca0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x2f6ca9u, gp[ebx]);
        this->push(0x2f6caau, gp[esi]);
        gp[esi] = this->read(0x2f6cabu, gp[ebp] + 8u, 4);
        gp[eax] = this->read(0x2f6caeu, gp[esi] + 8u, 4);
        this->s.xmm[0] = this->read_vector(0x2f6cb1u, gp[eax]);
        this->push(0x2f6cb4u, gp[edi]);
        gp[edi] = this->read(0x2f6cb5u, gp[esi], 4);
        gp[ebx] = gp[ecx];
        gp[ecx] = this->read(0x2f6cb9u, gp[esi] + 8u, 4);
        this->store_vector(0x2f6cbcu, gp[esp] + 0x20u, this->s.xmm[0]);
        this->s.xmm[0] = this->read_vector(0x2f6cc1u, gp[eax] + 0x10u);
        gp[eax] = gp[edi] + 0x10u;
        gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
        this->push(0x2f6ccbu, gp[eax]);
        this->push(0x2f6cccu, gp[ecx]);
        gp[ecx] = gp[esp] + 0x48u;
        this->store_vector(0x2f6cd1u, gp[esp] + 0x38u, this->s.xmm[0]);
        this->call_routed(route, 0x2f6cd6u, 0x2f6cdbu, logic::kComposeTransformTarget);
        gp[ecx] = this->read(0x2f6cdbu, gp[ebx] + 0xcu, 4);
        this->store(0x2f6cdeu, gp[esp] + 0x1cu, 4, gp[esi]);
        gp[edx] = gp[esp] + 0x20u;
        this->store(0x2f6ce6u, gp[esp] + 0x18u, 4, gp[edx]);
        gp[eax] = this->read(0x2f6ceau, gp[esi] + 4u, 4);
        gp[edi] = this->read(0x2f6cedu, gp[edi] + 0xcu, 4);
        this->store(0x2f6cf0u, gp[esp] + 0x14u, 4, gp[eax]);
        gp[eax] = this->read(0x2f6cf4u, gp[ebp] + 0x14u, 4);
        this->push(0x2f6cf7u, gp[eax]);
        gp[eax] = this->read(0x2f6cf8u, gp[ebp] + 0x10u, 4);
        this->push(0x2f6cfbu, gp[eax]);
        gp[eax] = this->read(0x2f6cfcu, gp[ebp] + 0xcu, 4);
        this->push(0x2f6cffu, gp[eax]);
        gp[eax] = gp[esp] + 0x1cu;
        this->store(0x2f6d04u, gp[esp] + 0x1cu, 4, gp[edi]);
        gp[edx] = this->read(0x2f6d08u, gp[ecx], 4);
        this->push(0x2f6d0au, gp[eax]);
        const auto vfn = this->read(0x2f6d0bu, gp[edx] + logic::kVtableGetClosestPointsOff, 4);
        this->call_routed(route, 0x2f6d0bu, 0x2f6d0eu, vfn);
        gp[edi] = this->pop(0x2f6d0eu);
        gp[esi] = this->pop(0x2f6d0fu);
        gp[ebx] = this->pop(0x2f6d10u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f6d13u);
        this->ret(0x2f6d14u, 16u);
        this->publish(0x2f6d14u);
    }

    void run() {
        const auto outcome = logic::collision_query_transform_agent_closest_points::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f6ca0u, 0x2f6d14u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_transform_agent_closest_points_detail
