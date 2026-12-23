#pragma once
// Boundary adapter for Havok BV-tree getPenetrations, 2F4DE0.
// ABI: __cdecl(bodyA, bodyB, input, collector), RET 0.
#include "physics/collision/native_tu15_collision_query_bv_tree_get_penetrations_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_get_penetrations_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_tree_get_penetrations;
using Outcome = logic::collision_query_bv_tree_get_penetrations::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_TREE_GET_PENETRATIONS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_TREE_GET_PENETRATIONS");
    return v;
}
enum Branch : unsigned {
    empty_hits,
    filtered_out,
    dispatched_complete,
    dispatched_early_exit,
    dispatched_heap_freed,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched_heap_freed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV-tree getPenetrations"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void prologue_and_query_aabb() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2f4de0u, gp[ebx]);
        gp[ebx] = gp[esp];
        gp[esp] = flags.minus(gp[esp], 8u, 4);
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.plus(gp[esp], 4u, 4);
        this->push(0x2f4decu, gp[ebp]);
        gp[ebp] = this->read(0x2f4dedu, gp[ebx] + 4u, 4);
        this->store(0x2f4df0u, gp[esp] + 4u, 4, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x2f4df6u, 0xffffffffu);
        this->push(0x2f4df8u, logic::kSehHandler);
        gp[eax] = this->read(0x2f4dfdu, fs, 4);
        this->push(0x2f4e03u, gp[eax]);
        this->store(0x2f4e04u, fs, 4, gp[esp]);
        this->push(0x2f4e0bu, gp[ebx]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);

        // Profiler begin
        gp[eax] = this->read(0x2f4e12u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[eax], this->read(0x2f4e17u, logic::globals::kProfilerLimit, 4), 4);
        set_low_byte(gp[ecx], flags.cf ? 1u : 0u);
        this->push(0x2f4e20u, gp[ecx]);
        gp[ecx] = gp[ebp] + 0xffffffefu;
        this->call_routed(route, 0x2f4e24u, 0x2f4e29u, logic::kInitBoolTarget);
        gp[ecx] = gp[ebp] + 0xffffffefu;
        this->call_routed(route, 0x2f4e2cu, 0x2f4e31u, logic::kReadBoolTarget);
        gp[edx] = gp[eax] & 0xffu;
        flags.logic(gp[edx] & gp[edx], 4);
        if (!flags.zf) {
            gp[eax] = this->read(0x2f4e38u, logic::globals::kProfilerCursor, 4);
            this->store(0x2f4e3du, gp[ebp] + 0xffffffe8u, 4, gp[eax]);
            gp[ecx] = this->read(0x2f4e40u, gp[ebp] + 0xffffffe8u, 4);
            this->store(0x2f4e43u, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2f4e49u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f4e4bu, gp[ebp] + 0xffffffe4u, 4, gp[eax]);
            gp[edx] = this->read(0x2f4e4eu, gp[ebp] + 0xffffffe8u, 4);
            gp[eax] = this->read(0x2f4e51u, gp[ebp] + 0xffffffe4u, 4);
            this->store(0x2f4e54u, gp[edx] + 4u, 4, gp[eax]);
            gp[ecx] = this->read(0x2f4e57u, gp[ebp] + 0xffffffe8u, 4);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f4e5du, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }

        // Compute AABB and query BV tree
        gp[ecx] = gp[ebp] + 0xffffffc0u;
        this->call_routed(route, 0x2f4e66u, 0x2f4e6bu, logic::kInitAabbTarget);
        gp[edx] = gp[ebp] + 0xffffffc0u;
        this->push(0x2f4e6eu, gp[edx]);
        gp[eax] = this->read(0x2f4e6fu, gp[ebx] + 0x10u, 4);
        this->push(0x2f4e72u, gp[eax]);
        gp[ecx] = this->read(0x2f4e73u, gp[ebx] + 0xcu, 4);
        this->push(0x2f4e76u, gp[ecx]);
        gp[edx] = this->read(0x2f4e77u, gp[ebx] + 8u, 4);
        this->push(0x2f4e7au, gp[edx]);
        this->call_routed(route, 0x2f4e7bu, 0x2f4e80u, logic::kComputeAabbTarget);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);

        gp[eax] = this->read(0x2f4e83u, gp[ebx] + 0xcu, 4);
        gp[ecx] = this->read(0x2f4e86u, gp[eax], 4);
        this->store(0x2f4e88u, gp[ebp] + 0xffffffbcu, 4, gp[ecx]);
        gp[edx] = gp[ebp] + 0xfffffdb4u;
        this->store(0x2f4e91u, gp[ebp] + 0xfffffda8u, 4, gp[edx]);
        this->store(0x2f4e97u, gp[ebp] + 0xfffffdacu, 4, 0u);
        gp[eax] = logic::kInplaceCapacity;
        gp[eax] = flags.logic(gp[eax] | logic::kDontDeallocateFlag, 4);
        this->store(0x2f4eabu, gp[ebp] + 0xfffffdb0u, 4, gp[eax]);
        this->store(0x2f4eb1u, gp[ebp] + 0xfffffffcu, 4, 0u);

        gp[ecx] = gp[ebp] + 0xfffffda8u;
        this->push(0x2f4ebeu, gp[ecx]);
        gp[edx] = gp[ebp] + 0xffffffc0u;
        this->push(0x2f4ec2u, gp[edx]);
        gp[eax] = this->read(0x2f4ec3u, gp[ebp] + 0xffffffbcu, 4);
        gp[edx] = this->read(0x2f4ec6u, gp[eax], 4);
        gp[ecx] = this->read(0x2f4ec8u, gp[ebp] + 0xffffffbcu, 4);
        const auto query_aabb = this->read(0x2f4ecbu, gp[edx] + logic::kVtableQueryAabbOff, 4);
        this->call_routed(route, 0x2f4ecbu, 0x2f4eceu, query_aabb);

        // Profiler mid
        gp[eax] = this->read(0x2f4eceu, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[eax], this->read(0x2f4ed3u, logic::globals::kProfilerLimit, 4), 4);
        set_low_byte(gp[ecx], flags.cf ? 1u : 0u);
        this->push(0x2f4edcu, gp[ecx]);
        gp[ecx] = gp[ebp] + 0xfffffda7u;
        this->call_routed(route, 0x2f4ee3u, 0x2f4ee8u, logic::kInitBoolTarget);
        gp[ecx] = gp[ebp] + 0xfffffda7u;
        this->call_routed(route, 0x2f4eeeu, 0x2f4ef3u, logic::kReadBoolTarget);
        gp[edx] = gp[eax] & 0xffu;
        flags.logic(gp[edx] & gp[edx], 4);
        if (!flags.zf) {
            gp[eax] = this->read(0x2f4efau, logic::globals::kProfilerCursor, 4);
            this->store(0x2f4effu, gp[ebp] + 0xfffffda0u, 4, gp[eax]);
            gp[ecx] = this->read(0x2f4f05u, gp[ebp] + 0xfffffda0u, 4);
            this->store(0x2f4f0bu, gp[ecx], 4, logic::globals::kProfilerTagMid);
            const auto ts = this->rdtsc(0x2f4f11u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f4f13u, gp[ebp] + 0xfffffd9cu, 4, gp[eax]);
            gp[edx] = this->read(0x2f4f19u, gp[ebp] + 0xfffffda0u, 4);
            gp[eax] = this->read(0x2f4f1fu, gp[ebp] + 0xfffffd9cu, 4);
            this->store(0x2f4f25u, gp[edx] + 4u, 4, gp[eax]);
            gp[ecx] = this->read(0x2f4f28u, gp[ebp] + 0xfffffda0u, 4);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f4f31u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
    }

    void prepare_hit_loop() {
        auto &gp = this->gp;
        gp[edx] = this->read(0x2f4f37u, gp[ebp] + 0xfffffd98u, 4);
        this->store(0x2f4f3du, gp[ebp] + 0xfffffd94u, 4, gp[edx]);
        gp[eax] = this->read(0x2f4f43u, gp[ebx] + 8u, 4);
        gp[ecx] = this->read(0x2f4f46u, gp[eax], 4);
        this->store(0x2f4f48u, gp[ebp] + 0xfffffd94u, 4, gp[ecx]);
        gp[edx] = this->read(0x2f4f4eu, gp[ebp] + 0xfffffd94u, 4);
        gp[eax] = this->read(0x2f4f54u, gp[edx], 4);
        gp[ecx] = this->read(0x2f4f56u, gp[ebp] + 0xfffffd94u, 4);
        const auto get_type_a = this->read(0x2f4f5cu, gp[eax] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f4f5cu, 0x2f4f5fu, get_type_a);
        this->store(0x2f4f5fu, gp[ebp] + 0xfffffd90u, 4, gp[eax]);
        gp[ecx] = this->read(0x2f4f65u, gp[ebp] + 0xfffffda8u, 4);
        this->store(0x2f4f6bu, gp[ebp] + 0xfffffd8cu, 4, gp[ecx]);
        gp[edx] = this->read(0x2f4f71u, gp[ebp] + 0xfffffdacu, 4);
        gp[eax] = this->read(0x2f4f77u, gp[ebp] + 0xfffffda8u, 4);
        gp[ecx] = gp[eax] + gp[edx] * 4u;
        this->store(0x2f4f80u, gp[ebp] + 0xfffffd88u, 4, gp[ecx]);
        gp[edx] = this->read(0x2f4f86u, gp[ebx] + 0xcu, 4);
        this->store(0x2f4f89u, gp[ebp] + 0xfffffd84u, 4, gp[edx]);
        gp[eax] = this->read(0x2f4f8fu, gp[ebx] + 0xcu, 4);
        gp[ecx] = this->read(0x2f4f92u, gp[eax] + 8u, 4);
        this->store(0x2f4f95u, gp[ebp] + 0xfffffd80u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2f4f9bu, gp[ebp] + 0xffffffbcu, 4);
        this->call_routed(route, 0x2f4f9eu, 0x2f4fa3u, logic::kGetContainerTarget);
        this->store(0x2f4fa3u, gp[ebp] + 0xfffffd74u, 4, gp[eax]);
    }

    bool has_next_hit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x2f4fa9u, gp[ebp] + 0xfffffd8cu, 4);
        flags.minus(gp[edx], this->read(0x2f4fafu, gp[ebp] + 0xfffffd88u, 4), 4);
        return !flags.zf;
    }

    bool filter_current_hit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f4fbbu, gp[ebp] + 0xfffffd8cu, 4);
        gp[ecx] = this->read(0x2f4fc1u, gp[eax], 4);
        this->push(0x2f4fc3u, gp[ecx]);
        gp[edx] = this->read(0x2f4fc4u, gp[ebp] + 0xfffffd74u, 4);
        this->push(0x2f4fcau, gp[edx]);
        gp[eax] = this->read(0x2f4fcbu, gp[ebx] + 0xcu, 4);
        this->push(0x2f4fceu, gp[eax]);
        gp[ecx] = this->read(0x2f4fcfu, gp[ebx] + 8u, 4);
        this->push(0x2f4fd2u, gp[ecx]);
        gp[edx] = this->read(0x2f4fd3u, gp[ebx] + 0x10u, 4);
        this->push(0x2f4fd6u, gp[edx]);
        gp[eax] = gp[ebp] + 0xfffffd73u;
        this->push(0x2f4fddu, gp[eax]);
        gp[ecx] = this->read(0x2f4fdeu, gp[ebx] + 0x10u, 4);
        gp[edx] = this->read(0x2f4fe1u, gp[ecx] + 4u, 4);
        gp[eax] = this->read(0x2f4fe4u, gp[ebx] + 0x10u, 4);
        gp[ecx] = this->read(0x2f4fe7u, gp[eax] + 4u, 4);
        gp[edx] = this->read(0x2f4feau, gp[edx], 4);
        const auto filter_fn = this->read(0x2f4fecu, gp[edx] + logic::kVtableFilterEnabledOff, 4);
        this->call_routed(route, 0x2f4fecu, 0x2f4feeu, filter_fn);
        gp[ecx] = gp[eax];
        this->call_routed(route, 0x2f4ff0u, 0x2f4ff5u, logic::kReadBoolTarget);
        gp[eax] = gp[eax] & 0xffu;
        flags.logic(gp[eax] & gp[eax], 4);
        return !flags.zf;
    }

    bool dispatch_hit_and_check_early_exit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = gp[ebp] + 0xfffffc70u;
        this->push(0x2f5006u, gp[ecx]);
        gp[edx] = this->read(0x2f5007u, gp[ebp] + 0xfffffd8cu, 4);
        gp[eax] = this->read(0x2f500du, gp[edx], 4);
        this->push(0x2f500fu, gp[eax]);
        gp[ecx] = this->read(0x2f5010u, gp[ebp] + 0xfffffd74u, 4);
        gp[edx] = this->read(0x2f5016u, gp[ecx], 4);
        gp[ecx] = this->read(0x2f5018u, gp[ebp] + 0xfffffd74u, 4);
        const auto get_shape = this->read(0x2f501eu, gp[edx] + logic::kVtableGetChildShapeOff, 4);
        this->call_routed(route, 0x2f501eu, 0x2f5021u, get_shape);
        this->store(0x2f5021u, gp[ebp] + 0xfffffc6cu, 4, gp[eax]);
        gp[eax] = this->read(0x2f5027u, gp[ebp] + 0xfffffd8cu, 4);
        gp[ecx] = this->read(0x2f502du, gp[eax], 4);
        this->store(0x2f502fu, gp[ebp] + 0xfffffc68u, 4, gp[ecx]);
        gp[edx] = this->read(0x2f5035u, gp[ebp] + 0xfffffc6cu, 4);
        this->store(0x2f503bu, gp[ebp] + 0xfffffd78u, 4, gp[edx]);
        gp[eax] = this->read(0x2f5041u, gp[ebp] + 0xfffffc68u, 4);
        this->store(0x2f5047u, gp[ebp] + 0xfffffd7cu, 4, gp[eax]);
        gp[ecx] = this->read(0x2f504du, gp[ebp] + 0xfffffc6cu, 4);
        gp[edx] = this->read(0x2f5053u, gp[ecx], 4);
        gp[ecx] = this->read(0x2f5055u, gp[ebp] + 0xfffffc6cu, 4);
        const auto get_type_b = this->read(0x2f505bu, gp[edx] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f505bu, 0x2f505eu, get_type_b);
        this->store(0x2f505eu, gp[ebp] + 0xfffffc64u, 4, gp[eax]);
        gp[eax] = this->read(0x2f5064u, gp[ebx] + 0x10u, 4);
        gp[ecx] = this->read(0x2f5067u, gp[eax], 4);
        gp[edx] = this->read(0x2f5069u, gp[ebp] + 0xfffffd90u, 4);
        gp[edx] = flags.shift(gp[edx], 7u, 4);
        gp[eax] = logic::kPenetrationsTableOff + gp[ecx] + gp[edx];
        gp[ecx] = this->read(0x2f5079u, gp[ebp] + 0xfffffc64u, 4);
        gp[edx] = this->read(0x2f507fu, gp[eax] + gp[ecx] * 4u, 4);
        this->store(0x2f5082u, gp[ebp] + 0xfffffc60u, 4, gp[edx]);
        gp[eax] = this->read(0x2f5088u, gp[ebx] + 0x14u, 4);
        this->push(0x2f508bu, gp[eax]);
        gp[ecx] = this->read(0x2f508cu, gp[ebx] + 0x10u, 4);
        this->push(0x2f508fu, gp[ecx]);
        gp[edx] = gp[ebp] + 0xfffffd78u;
        this->push(0x2f5096u, gp[edx]);
        gp[eax] = this->read(0x2f5097u, gp[ebx] + 8u, 4);
        this->push(0x2f509au, gp[eax]);
        const auto pen_fn = this->read(0x2f509bu, gp[ebp] + 0xfffffc60u, 4);
        this->call_routed(route, 0x2f509bu, 0x2f50a1u, pen_fn);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);

        gp[ecx] = gp[ebp] + 0xfffffc5fu;
        this->push(0x2f50aau, gp[ecx]);
        gp[ecx] = this->read(0x2f50abu, gp[ebx] + 0x14u, 4);
        this->call_routed(route, 0x2f50aeu, 0x2f50b3u, logic::kCheckEarlyExitTarget);
        gp[ecx] = gp[eax];
        this->call_routed(route, 0x2f50b5u, 0x2f50bau, logic::kReadBoolTarget);
        gp[edx] = gp[eax] & 0xffu;
        flags.logic(gp[edx] & gp[edx], 4);
        return !flags.zf;
    }

    void advance_hit_cursor() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f50c3u, gp[ebp] + 0xfffffd8cu, 4);
        gp[eax] = flags.plus(gp[eax], 4u, 4);
        this->store(0x2f50ccu, gp[ebp] + 0xfffffd8cu, 4, gp[eax]);
    }

    bool finish_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;

        // Profiler end
        gp[ecx] = this->read(0x2f50d7u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f50ddu, logic::globals::kProfilerLimit, 4), 4);
        set_low_byte(gp[edx], flags.cf ? 1u : 0u);
        this->push(0x2f50e6u, gp[edx]);
        gp[ecx] = gp[ebp] + 0xfffffc5eu;
        this->call_routed(route, 0x2f50edu, 0x2f50f2u, logic::kInitBoolTarget);
        gp[ecx] = gp[ebp] + 0xfffffc5eu;
        this->call_routed(route, 0x2f50f8u, 0x2f50fdu, logic::kReadBoolTarget);
        gp[eax] = gp[eax] & 0xffu;
        flags.logic(gp[eax] & gp[eax], 4);
        if (!flags.zf) {
            gp[ecx] = this->read(0x2f5104u, logic::globals::kProfilerCursor, 4);
            this->store(0x2f510au, gp[ebp] + 0xfffffc58u, 4, gp[ecx]);
            gp[edx] = this->read(0x2f5110u, gp[ebp] + 0xfffffc58u, 4);
            this->store(0x2f5116u, gp[edx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2f511cu);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f511eu, gp[ebp] + 0xfffffc54u, 4, gp[eax]);
            gp[eax] = this->read(0x2f5124u, gp[ebp] + 0xfffffc58u, 4);
            gp[ecx] = this->read(0x2f512au, gp[ebp] + 0xfffffc54u, 4);
            this->store(0x2f5130u, gp[eax] + 4u, 4, gp[ecx]);
            gp[edx] = this->read(0x2f5133u, gp[ebp] + 0xfffffc58u, 4);
            gp[edx] = flags.plus(gp[edx], logic::kProfilerEntryStride, 4);
            this->store(0x2f513cu, logic::globals::kProfilerCursor, 4, gp[edx]);
        }

        // Cleanup hit array
        this->store(0x2f5142u, gp[ebp] + 0xfffffffcu, 4, 0xffffffffu);
        gp[eax] = this->read(0x2f5149u, gp[ebp] + 0xfffffdb0u, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kDontDeallocateFlag, 4);
        bool heap_freed = false;
        if (flags.zf) {
            heap_freed = true;
            gp[ecx] = this->read(0x2f5156u, gp[ebp] + 0xfffffdb0u, 4);
            gp[ecx] = flags.logic(gp[ecx] & logic::kCapacityMask, 4);
            this->store(0x2f5162u, gp[ebp] + 0xfffffc50u, 4, gp[ecx]);
            gp[edx] = this->read(0x2f5168u, gp[ebp] + 0xfffffda8u, 4);
            this->store(0x2f516eu, gp[ebp] + 0xfffffc4cu, 4, gp[edx]);
            this->call_routed(route, 0x2f5174u, 0x2f5179u, logic::kGetAllocatorTarget);
            this->store(0x2f5179u, gp[ebp] + 0xfffffc48u, 4, gp[eax]);
            this->push(0x2f517fu, logic::kHeapFreeClassId);
            gp[eax] = this->read(0x2f5181u, gp[ebp] + 0xfffffc50u, 4);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            this->push(0x2f518au, gp[eax]);
            gp[ecx] = this->read(0x2f518bu, gp[ebp] + 0xfffffc4cu, 4);
            this->push(0x2f5191u, gp[ecx]);
            gp[edx] = this->read(0x2f5192u, gp[ebp] + 0xfffffc48u, 4);
            gp[eax] = this->read(0x2f5198u, gp[edx], 4);
            gp[ecx] = this->read(0x2f519au, gp[ebp] + 0xfffffc48u, 4);
            const auto free_fn = this->read(0x2f51a0u, gp[eax] + logic::kVtableHeapFreeOff, 4);
            this->call_routed(route, 0x2f51a0u, 0x2f51a3u, free_fn);
        }

        gp[ecx] = this->read(0x2f51a3u, gp[ebp] + 0xfffffff4u, 4);
        this->store(0x2f51a6u, fs, 4, gp[ecx]);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f51afu);
        gp[esp] = gp[ebx];
        gp[ebx] = this->pop(0x2f51b2u);
        this->ret(0x2f51b3u, 0u);
        this->publish(0x2f51b3u);
        return heap_freed;
    }

    void run() {
        const auto outcome = logic::collision_query_bv_tree_get_penetrations::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f4de0u, 0x2f51b3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_tree_get_penetrations_detail
