#pragma once
// Boundary adapter for Havok BV-tree agent getClosestPoints, 2F4880.
// ABI: __thiscall(this=ECX, bodyA, bodyB, input, output), RET 16.
#include "physics/collision/native_tu15_collision_query_bv_tree_closest_points_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_closest_points_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_tree_closest_points;
using Outcome = logic::collision_query_bv_tree_closest_points::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_TREE_CLOSEST_POINTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_TREE_CLOSEST_POINTS");
    return v;
}
enum Branch : unsigned {
    empty_unprofiled,
    empty_profiled,
    dispatched_unprofiled,
    dispatched_profiled,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched_profiled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV-tree closest points"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool prologue_and_update_children() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool prof = false;
        this->push(0x2f4880u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x2f488cu, logic::globals::kProfilerLimit, 4);
        this->push(0x2f4891u, gp[ebx]);
        gp[ebx] = gp[ecx];
        gp[ecx] = this->read(0x2f4894u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        this->push(0x2f489cu, gp[esi]);
        this->push(0x2f489du, gp[edi]);
        if (flags.cf) {
            prof = true;
            this->store(0x2f48a0u, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2f48a6u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f48a8u, gp[esp] + 0xcu, 4, gp[eax]);
            gp[eax] = this->read(0x2f48acu, gp[esp] + 0xcu, 4);
            this->store(0x2f48b0u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f48b6u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[ecx] = this->read(0x2f48bcu, gp[ebp] + 0x10u, 4);
        gp[edi] = this->read(0x2f48bfu, gp[ebp] + 0xcu, 4);
        gp[edx] = this->read(0x2f48c2u, gp[ebp] + 8u, 4);
        this->push(0x2f48c5u, logic::globals::kUpdateCallbackFn);
        this->push(0x2f48cau, gp[ecx]);
        this->push(0x2f48cbu, gp[edi]);
        this->push(0x2f48ccu, gp[edx]);
        gp[ecx] = gp[ebx];
        this->call_routed(route, 0x2f48cfu, 0x2f48d4u, logic::globals::kUpdateAgentsTarget);
        gp[ecx] = this->read(0x2f48d4u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f48dau, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            prof = true;
            this->store(0x2f48e2u, gp[ecx], 4, logic::globals::kProfilerTagMid);
            const auto ts = this->rdtsc(0x2f48e8u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f48eau, gp[esp] + 0xcu, 4, gp[eax]);
            gp[eax] = this->read(0x2f48eeu, gp[esp] + 0xcu, 4);
            this->store(0x2f48f2u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f48f8u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        return prof;
    }

    bool prepare_child_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f48feu, gp[ebx] + 0x10u, 4);
        gp[esi] = this->read(0x2f4901u, gp[ebx] + 0xcu, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        gp[eax] = gp[esi];
        gp[ebx] = gp[eax] + gp[edx] * 4u;
        flags.minus(gp[esi], gp[ebx], 4);
        gp[edx] = this->read(0x2f490eu, gp[edi] + 8u, 4);
        gp[eax] = this->read(0x2f4911u, gp[edi], 4);
        this->store(0x2f4913u, gp[esp] + 0x1cu, 4, gp[edi]);
        this->store(0x2f4917u, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edi] = this->read(0x2f491bu, gp[eax] + 0xcu, 4);
        return !flags.zf;
    }

    void dispatch_children() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        for (;;) {
            gp[ecx] = this->read(0x2f4920u, gp[esi], 4);
            gp[edx] = this->read(0x2f4922u, gp[edi], 4);
            gp[eax] = gp[esp] + 0x20u;
            this->push(0x2f4928u, gp[eax]);
            this->push(0x2f4929u, gp[ecx]);
            gp[ecx] = gp[edi];
            const auto get_shape = this->read(0x2f492cu, gp[edx] + logic::kVtableGetChildShapeOff, 4);
            this->call_routed(route, 0x2f492cu, 0x2f492fu, get_shape);
            gp[ecx] = this->read(0x2f492fu, gp[esi], 4);
            this->store(0x2f4931u, gp[esp] + 0x10u, 4, gp[eax]);
            gp[eax] = this->read(0x2f4935u, gp[ebp] + 0x14u, 4);
            this->push(0x2f4938u, gp[eax]);
            gp[eax] = this->read(0x2f4939u, gp[ebp] + 0x10u, 4);
            this->push(0x2f493cu, gp[eax]);
            gp[eax] = gp[esp] + 0x18u;
            this->store(0x2f4941u, gp[esp] + 0x1cu, 4, gp[ecx]);
            gp[ecx] = this->read(0x2f4945u, gp[esi] + 8u, 4);
            gp[edx] = this->read(0x2f4948u, gp[ecx], 4);
            this->push(0x2f494au, gp[eax]);
            gp[eax] = this->read(0x2f494bu, gp[ebp] + 8u, 4);
            this->push(0x2f494eu, gp[eax]);
            const auto child_fn = this->read(0x2f494fu, gp[edx] + logic::kVtableGetClosestPointsOff, 4);
            this->call_routed(route, 0x2f494fu, 0x2f4952u, child_fn);
            gp[esi] = flags.plus(gp[esi], logic::kChildEntryStride, 4);
            flags.minus(gp[esi], gp[ebx], 4);
            if (flags.zf) break;
        }
        gp[ecx] = this->read(0x2f4959u, logic::globals::kProfilerCursor, 4);
    }

    bool profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool prof = false;
        flags.minus(gp[ecx], this->read(0x2f495fu, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            prof = true;
            this->store(0x2f4967u, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2f496du);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f496fu, gp[esp] + 0xcu, 4, gp[eax]);
            gp[edx] = this->read(0x2f4973u, gp[esp] + 0xcu, 4);
            this->store(0x2f4977u, gp[ecx] + 4u, 4, gp[edx]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f497du, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2f4983u);
        gp[esi] = this->pop(0x2f4984u);
        gp[ebx] = this->pop(0x2f4985u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f4988u);
        this->ret(0x2f4989u, 16u);
        this->publish(0x2f4989u);
        return prof;
    }

    void run() {
        const auto outcome = logic::collision_query_bv_tree_closest_points::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f4880u, 0x2f4989u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_tree_closest_points_detail
