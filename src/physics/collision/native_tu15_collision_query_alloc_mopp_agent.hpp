#pragma once
// Boundary adapter for Havok MOPP collision agent factory, 3040D0
// (native_tu15_collision_query_alloc_mopp_agent_systems.hpp).
// ABI: __cdecl(bodyA, bodyB, input), returns agent* in EAX, RET 0.
// HALO2_REFERENCE_COLLISION_QUERY_ALLOC_MOPP_AGENT=1 restores the translated body.
// HALO2_VERIFY_COLLISION_QUERY_ALLOC_MOPP_AGENT=1 records the native run and
// replays the unmodified translated body against it.
#include "physics/collision/native_tu15_collision_query_alloc_mopp_agent_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_alloc_mopp_agent_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_alloc_mopp_agent;
using Outcome = logic::collision_query_alloc_mopp_agent::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_ALLOC_MOPP_AGENT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_ALLOC_MOPP_AGENT");
    return v;
}
enum Branch : unsigned {
    allocated,
    branch_count,
};
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query alloc MOPP agent"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void allocate_and_construct() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x3040d0u, 0xffffffffu);
        this->push(0x3040d2u, logic::kSehHandler);
        gp[eax] = this->read(0x3040d7u, fs, 4);
        this->push(0x3040ddu, gp[eax]);
        this->store(0x3040deu, fs, 4, gp[esp]);
        this->push(0x3040e5u, gp[ecx]);
        gp[ecx] = this->read(0x3040e6u, logic::globals::kAllocatorPtr, 4);
        gp[eax] = this->read(0x3040ecu, gp[ecx], 4);
        this->push(0x3040eeu, gp[esi]);
        this->push(0x3040efu, logic::kAllocClassId);
        this->push(0x3040f1u, logic::kAgentBytes);
        const auto alloc_fn = this->read(0x3040f3u, gp[eax] + 0x10u, 4);
        this->call_routed(route, 0x3040f3u, 0x3040f6u, alloc_fn);
        gp[esi] = gp[eax];
        this->store(0x3040f8u, gp[esi] + 4u, 2, logic::kAgentBytes);
        this->store(0x3040feu, gp[esp] + 4u, 4, gp[esi]);
        gp[ecx] = this->read(0x304102u, gp[esp] + 0x24u, 4);
        this->push(0x304106u, gp[ecx]);
        gp[ecx] = gp[esi];
        this->store(0x304109u, gp[esp] + 0x14u, 4, 0u);
        this->call_routed(route, 0x304111u, 0x304116u, logic::globals::kBaseCtorTarget);
        gp[ecx] = this->read(0x304116u, gp[esp] + 8u, 4);
        this->store(0x30411au, gp[esi], 4, logic::kAgentVtable);
        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x304122u);
        this->store(0x304123u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x30412du, 0u);
        this->publish(0x30412du);
    }

    void run() {
        const auto outcome = logic::collision_query_alloc_mopp_agent::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x3040d0u, 0x30412du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_alloc_mopp_agent_detail
