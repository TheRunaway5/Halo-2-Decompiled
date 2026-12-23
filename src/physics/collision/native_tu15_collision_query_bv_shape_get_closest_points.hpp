#pragma once
// Boundary adapter for Havok bounding-volume shape getClosestPoints, 2F1590.
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
#include "physics/collision/native_tu15_collision_query_bv_shape_get_closest_points_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_bv_shape_get_closest_points_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_shape_get_closest_points;
using Outcome = logic::collision_query_bv_shape_get_closest_points::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_SHAPE_GET_CLOSEST_POINTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_SHAPE_GET_CLOSEST_POINTS");
    return v;
}
enum Branch : unsigned {
    bv_miss_unprofiled,
    bv_miss_profiled,
    bv_hit_unprofiled,
    bv_hit_profiled,
    branch_count,
};
static_assert(unsigned(Outcome::bv_hit_profiled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV shape getClosestPoints"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool prologue_and_profile_begin() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        gp[eax] = this->read(0x2f1590u, fs, 4);
        gp[ecx] = this->read(0x2f1596u, logic::globals::kProfilerCursor, 4);
        this->push(0x2f159cu, 0xffffffffu);
        this->push(0x2f159eu, logic::kSehHandler);
        this->push(0x2f15a3u, gp[eax]);
        this->store(0x2f15a4u, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x2f15aeu, gp[ebx]);
        this->push(0x2f15afu, gp[ebp]);
        this->push(0x2f15b0u, gp[esi]);
        flags.minus(gp[ecx], this->read(0x2f15b1u, logic::globals::kProfilerLimit, 4), 4);
        set_low_byte(gp[eax], flags.cf ? 1u : 0u);
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        this->push(0x2f15bcu, gp[edi]);
        if (flags.zf) return false;
        this->store(0x2f15bfu, gp[ecx], 4, logic::globals::kProfilerTagBegin);
        const auto ts = this->rdtsc(0x2f15c5u);
        gp[eax] = std::uint32_t(ts);
        gp[edx] = std::uint32_t(ts >> 32u);
        this->store(0x2f15c7u, gp[esp] + 0x10u, 4, gp[eax]);
        gp[eax] = this->read(0x2f15cbu, gp[esp] + 0x10u, 4);
        this->store(0x2f15cfu, gp[ecx] + 4u, 4, gp[eax]);
        gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
        this->store(0x2f15d5u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        return true;
    }

    bool test_outer_bv() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f15dbu, gp[esp] + 0x38u, 4);
        gp[ecx] = this->read(0x2f15dfu, gp[eax] + 8u, 4);
        gp[ebp] = this->read(0x2f15e2u, gp[eax], 4);
        this->store(0x2f15e4u, gp[esp] + 0x24u, 4, gp[eax]);
        this->store(0x2f15e8u, gp[esp] + 0x20u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2f15ecu, gp[ebp] + 0xcu, 4);
        gp[edx] = this->read(0x2f15efu, gp[eax] + 4u, 4);
        this->store(0x2f15f2u, gp[esp] + 0x1cu, 4, gp[edx]);
        this->store(0x2f15f6u, gp[esp] + 0x18u, 4, gp[ecx]);
        gp[eax] = this->read(0x2f15fau, gp[ecx], 4);
        const auto get_type_a = this->read(0x2f15fcu, gp[eax] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f15fcu, 0x2f15ffu, get_type_a);
        gp[ebx] = this->read(0x2f15ffu, gp[esp] + 0x3cu, 4);
        gp[ecx] = this->read(0x2f1603u, gp[ebx], 4);
        gp[edx] = this->read(0x2f1605u, gp[ecx], 4);
        gp[esi] = gp[eax];
        const auto get_type_b = this->read(0x2f1609u, gp[edx] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f1609u, 0x2f160cu, get_type_b);
        gp[edi] = this->read(0x2f160cu, gp[esp] + 0x40u, 4);
        gp[esi] = flags.shift(gp[esi], 5u, 4);
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        this->store(0x2f1615u, gp[esp] + 0x3cu, 4, gp[eax]);
        gp[eax] = this->read(0x2f1619u, gp[edi], 4);
        gp[esi] = this->read(0x2f161bu, logic::kPenetrationsTableOff + gp[eax] + gp[esi] * 4u, 4);
        this->store(0x2f1622u, gp[esp] + 0x10u, 4, logic::kFlagCollectorVtable);
        this->store(0x2f162au, gp[esp] + 0x14u, 1, 0u);
        gp[ecx] = gp[esp] + 0x10u;
        this->push(0x2f1633u, gp[ecx]);
        this->push(0x2f1634u, gp[edi]);
        gp[edx] = gp[esp] + 0x20u;
        this->push(0x2f1639u, gp[ebx]);
        this->push(0x2f163au, gp[edx]);
        this->store(0x2f163bu, gp[esp] + 0x40u, 4, 0u);
        this->call_routed(route, 0x2f1643u, 0x2f1645u, gp[esi]);
        set_low_byte(gp[eax], this->read(0x2f1645u, gp[esp] + 0x24u, 1));
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        return !flags.zf;
    }

    bool dispatch_inner_closest_points() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool prof = false;
        gp[ecx] = this->read(0x2f1650u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f1656u, logic::globals::kProfilerLimit, 4), 4);
        if (flags.cf) {
            prof = true;
            this->store(0x2f165eu, gp[ecx], 4, logic::globals::kProfilerTagHit);
            const auto ts = this->rdtsc(0x2f1664u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f1666u, gp[esp] + 0x38u, 4, gp[eax]);
            gp[eax] = this->read(0x2f166au, gp[esp] + 0x38u, 4);
            this->store(0x2f166eu, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f1674u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edx] = this->read(0x2f167au, gp[esp] + 0x24u, 4);
        gp[ecx] = this->read(0x2f167eu, gp[ebp] + 0x10u, 4);
        gp[eax] = this->read(0x2f1681u, gp[edx] + 4u, 4);
        this->store(0x2f1684u, gp[esp] + 0x1cu, 4, gp[eax]);
        this->store(0x2f1688u, gp[esp] + 0x18u, 4, gp[ecx]);
        gp[edx] = this->read(0x2f168cu, gp[ecx], 4);
        const auto get_inner_type = this->read(0x2f168eu, gp[edx] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f168eu, 0x2f1691u, get_inner_type);
        gp[edx] = this->read(0x2f1691u, gp[esp] + 0x44u, 4);
        gp[ebp] = this->read(0x2f1695u, gp[esp] + 0x3cu, 4);
        gp[ecx] = this->read(0x2f1699u, gp[edi], 4);
        this->push(0x2f169bu, gp[edx]);
        this->push(0x2f169cu, gp[edi]);
        gp[eax] = flags.shift(gp[eax], 5u, 4);
        gp[edx] = gp[esp] + 0x20u;
        this->push(0x2f16a4u, gp[ebx]);
        gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        this->push(0x2f16a7u, gp[edx]);
        const auto closest_fn = this->read(0x2f16a8u, logic::kClosestPointsTableOff + gp[ecx] + gp[eax] * 4u, 4);
        this->call_routed(route, 0x2f16a8u, 0x2f16afu, closest_fn);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        return prof;
    }

    bool profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        bool prof = false;
        gp[ecx] = this->read(0x2f16b2u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f16b8u, logic::globals::kProfilerLimit, 4), 4);
        gp[edi] = this->pop(0x2f16beu);
        gp[esi] = this->pop(0x2f16bfu);
        gp[ebp] = this->pop(0x2f16c0u);
        gp[ebx] = this->pop(0x2f16c1u);
        if (flags.cf) {
            prof = true;
            this->store(0x2f16c4u, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2f16cau);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f16ccu, gp[esp] + 0x28u, 4, gp[eax]);
            gp[eax] = this->read(0x2f16d0u, gp[esp] + 0x28u, 4);
            this->store(0x2f16d4u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f16dau, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[ecx] = this->read(0x2f16e0u, gp[esp] + 0x18u, 4);
        this->store(0x2f16e4u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x2f16eeu, 0u);
        this->publish(0x2f16eeu);
        return prof;
    }

    void run() {
        const auto outcome = logic::collision_query_bv_shape_get_closest_points::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f1590u, 0x2f16eeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_shape_get_closest_points_detail
