#pragma once
// Boundary adapter for Havok BV-tree agent linearCast, 2F4580.
// ABI: __thiscall(this=ECX, bodyA, bodyB, input, castCollector, startCollector), RET 20.
#include "physics/collision/native_tu15_collision_query_bv_tree_linear_cast_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_linear_cast_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_tree_linear_cast;
using Outcome = logic::collision_query_bv_tree_linear_cast::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_TREE_LINEAR_CAST");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_TREE_LINEAR_CAST");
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
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV-tree linear cast"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool prologue_and_update_children() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool prof = false;
        this->push(0x2f4580u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x2f458cu, logic::globals::kProfilerLimit, 4);
        this->push(0x2f4591u, gp[ebx]);
        gp[ebx] = gp[ecx];
        gp[ecx] = this->read(0x2f4594u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        this->push(0x2f459cu, gp[esi]);
        this->push(0x2f459du, gp[edi]);
        if (flags.cf) {
            prof = true;
            this->store(0x2f45a0u, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2f45a6u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f45a8u, gp[esp] + 0xcu, 4, gp[eax]);
            gp[eax] = this->read(0x2f45acu, gp[esp] + 0xcu, 4);
            this->store(0x2f45b0u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f45b6u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[ecx] = this->read(0x2f45bcu, gp[ebp] + 0x10u, 4);
        gp[edi] = this->read(0x2f45bfu, gp[ebp] + 0xcu, 4);
        gp[edx] = this->read(0x2f45c2u, gp[ebp] + 8u, 4);
        this->push(0x2f45c5u, logic::globals::kUpdateCallbackFn);
        this->push(0x2f45cau, gp[ecx]);
        this->push(0x2f45cbu, gp[edi]);
        this->push(0x2f45ccu, gp[edx]);
        gp[ecx] = gp[ebx];
        this->call_routed(route, 0x2f45cfu, 0x2f45d4u, logic::kUpdateAgentsTarget);
        gp[ecx] = this->read(0x2f45d4u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f45dau, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            prof = true;
            this->store(0x2f45e2u, gp[ecx], 4, logic::globals::kProfilerTagMid);
            const auto ts = this->rdtsc(0x2f45e8u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f45eau, gp[esp] + 0xcu, 4, gp[eax]);
            gp[eax] = this->read(0x2f45eeu, gp[esp] + 0xcu, 4);
            this->store(0x2f45f2u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f45f8u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        return prof;
    }

    bool prepare_child_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f45feu, gp[ebx] + 0x10u, 4);
        gp[esi] = this->read(0x2f4601u, gp[ebx] + 0xcu, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        gp[eax] = gp[esi];
        gp[ebx] = gp[eax] + gp[edx] * 4u;
        flags.minus(gp[esi], gp[ebx], 4);
        gp[edx] = this->read(0x2f460eu, gp[edi] + 8u, 4);
        gp[eax] = this->read(0x2f4611u, gp[edi], 4);
        this->store(0x2f4613u, gp[esp] + 0x1cu, 4, gp[edi]);
        this->store(0x2f4617u, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edi] = this->read(0x2f461bu, gp[eax] + 0xcu, 4);
        return !flags.zf;
    }

    void dispatch_children() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        for (;;) {
            gp[ecx] = this->read(0x2f4620u, gp[esi], 4);
            gp[edx] = this->read(0x2f4622u, gp[edi], 4);
            gp[eax] = gp[esp] + 0x20u;
            this->push(0x2f4628u, gp[eax]);
            this->push(0x2f4629u, gp[ecx]);
            gp[ecx] = gp[edi];
            const auto get_shape = this->read(0x2f462cu, gp[edx] + logic::kVtableGetChildShapeOff, 4);
            this->call_routed(route, 0x2f462cu, 0x2f462fu, get_shape);
            gp[ecx] = this->read(0x2f462fu, gp[esi], 4);
            this->store(0x2f4631u, gp[esp] + 0x10u, 4, gp[eax]);
            gp[eax] = this->read(0x2f4635u, gp[ebp] + 0x18u, 4);
            this->push(0x2f4638u, gp[eax]);
            gp[eax] = this->read(0x2f4639u, gp[ebp] + 0x14u, 4);
            this->push(0x2f463cu, gp[eax]);
            gp[eax] = this->read(0x2f463du, gp[ebp] + 0x10u, 4);
            this->push(0x2f4640u, gp[eax]);
            gp[eax] = gp[esp] + 0x1cu;
            this->store(0x2f4645u, gp[esp] + 0x20u, 4, gp[ecx]);
            gp[ecx] = this->read(0x2f4649u, gp[esi] + 8u, 4);
            gp[edx] = this->read(0x2f464cu, gp[ecx], 4);
            this->push(0x2f464eu, gp[eax]);
            gp[eax] = this->read(0x2f464fu, gp[ebp] + 8u, 4);
            this->push(0x2f4652u, gp[eax]);
            const auto child_fn = this->read(0x2f4653u, gp[edx] + logic::kVtableLinearCastOff, 4);
            this->call_routed(route, 0x2f4653u, 0x2f4656u, child_fn);
            gp[esi] = flags.plus(gp[esi], logic::kChildEntryStride, 4);
            flags.minus(gp[esi], gp[ebx], 4);
            if (flags.zf) break;
        }
        gp[ecx] = this->read(0x2f465du, logic::globals::kProfilerCursor, 4);
    }

    bool profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool prof = false;
        flags.minus(gp[ecx], this->read(0x2f4663u, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            prof = true;
            this->store(0x2f466bu, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2f4671u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f4673u, gp[esp] + 0xcu, 4, gp[eax]);
            gp[edx] = this->read(0x2f4677u, gp[esp] + 0xcu, 4);
            this->store(0x2f467bu, gp[ecx] + 4u, 4, gp[edx]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f4681u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2f4687u);
        gp[esi] = this->pop(0x2f4688u);
        gp[ebx] = this->pop(0x2f4689u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f468cu);
        this->ret(0x2f468du, 20u);
        this->publish(0x2f468du);
        return prof;
    }

    void run() {
        const auto outcome = logic::collision_query_bv_tree_linear_cast::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f4580u, 0x2f468du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_tree_linear_cast_detail
