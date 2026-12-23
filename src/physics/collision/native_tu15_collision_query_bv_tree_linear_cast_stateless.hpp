#pragma once
// Boundary adapter for Havok stateless BV-tree linearCast, 2F4690.
// ABI: __cdecl(bodyA, bodyB, input, castCollector, startCollector), RET 0.
#include "physics/collision/native_tu15_collision_query_bv_tree_linear_cast_stateless_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_linear_cast_stateless_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_tree_linear_cast_stateless;
using Outcome = logic::collision_query_bv_tree_linear_cast_stateless::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_TREE_LINEAR_CAST_STATELESS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_TREE_LINEAR_CAST_STATELESS");
    return v;
}
enum Branch : unsigned {
    empty_hits,
    filtered_out,
    dispatched_inplace,
    dispatched_heap_freed,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched_heap_freed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV-tree linear cast stateless"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void prologue_and_query_aabb() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2f4690u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        this->push(0x2f4696u, 0xffffffffu);
        this->push(0x2f4698u, logic::kSehHandler);
        gp[eax] = this->read(0x2f469du, fs, 4);
        this->push(0x2f46a3u, gp[eax]);
        this->store(0x2f46a4u, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x2f46b1u, logic::globals::kProfilerCursor, 4);
        this->push(0x2f46b7u, gp[ebx]);
        this->push(0x2f46b8u, gp[esi]);
        flags.minus(gp[ecx], this->read(0x2f46b9u, logic::globals::kProfilerLimit, 4), 4);
        set_low_byte(gp[eax], flags.cf ? 1u : 0u);
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        this->push(0x2f46c4u, gp[edi]);
        if (!flags.zf) {
            this->store(0x2f46c7u, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2f46cdu);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f46cfu, gp[esp] + 0x14u, 4, gp[eax]);
            gp[eax] = this->read(0x2f46d3u, gp[esp] + 0x14u, 4);
            this->store(0x2f46d7u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f46ddu, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->read(0x2f46e3u, gp[ebp] + 0x10u, 4);
        gp[ebx] = this->read(0x2f46e6u, gp[ebp] + 0xcu, 4);
        gp[esi] = this->read(0x2f46e9u, gp[ebp] + 8u, 4);
        gp[ecx] = gp[esp] + 0x30u;
        this->push(0x2f46f0u, gp[ecx]);
        this->push(0x2f46f1u, gp[edi]);
        this->push(0x2f46f2u, gp[ebx]);
        this->push(0x2f46f3u, gp[esi]);
        this->call_routed(route, 0x2f46f4u, 0x2f46f9u, logic::kComputeSweptAabbTarget);
        gp[ebx] = this->read(0x2f46f9u, gp[ebx], 4);
        gp[edx] = gp[esp] + 0x6cu;
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        this->store(0x2f4704u, gp[esp] + 0x50u, 4, gp[edx]);
        this->store(0x2f4708u, gp[esp] + 0x54u, 4, gp[eax]);
        this->store(0x2f470cu, gp[esp] + 0x58u, 4, logic::kInplaceCapacityFlags);
        gp[ecx] = gp[esp] + 0x50u;
        this->push(0x2f4718u, gp[ecx]);
        gp[edx] = gp[esp] + 0x34u;
        this->store(0x2f471du, gp[esp] + 0x370u, 4, gp[eax]);
        gp[eax] = this->read(0x2f4724u, gp[ebx], 4);
        this->push(0x2f4726u, gp[edx]);
        gp[ecx] = gp[ebx];
        const auto query_aabb = this->read(0x2f4729u, gp[eax] + logic::kVtableQueryAabbOff, 4);
        this->call_routed(route, 0x2f4729u, 0x2f472cu, query_aabb);
        gp[eax] = this->read(0x2f472cu, logic::globals::kProfilerLimit, 4);
        gp[ecx] = this->read(0x2f4731u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        set_low_byte(gp[eax], flags.cf ? 1u : 0u);
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (!flags.zf) {
            this->store(0x2f4740u, gp[ecx], 4, logic::globals::kProfilerTagMid);
            const auto ts = this->rdtsc(0x2f4746u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f4748u, gp[esp] + 0x14u, 4, gp[eax]);
            gp[eax] = this->read(0x2f474cu, gp[esp] + 0x14u, 4);
            this->store(0x2f4750u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f4756u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
    }

    bool prepare_hit_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2f475cu, gp[esi], 4);
        gp[edx] = this->read(0x2f475eu, gp[ecx], 4);
        const auto get_type = this->read(0x2f4760u, gp[edx] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f4760u, 0x2f4763u, get_type);
        gp[esi] = this->read(0x2f4763u, gp[esp] + 0x50u, 4);
        gp[ecx] = this->read(0x2f4767u, gp[ebp] + 0xcu, 4);
        gp[ebx] = this->read(0x2f476au, gp[ebx] + 0xcu, 4);
        this->store(0x2f476du, gp[esp] + 0x14u, 4, gp[eax]);
        gp[eax] = this->read(0x2f4771u, gp[esp] + 0x54u, 4);
        gp[eax] = gp[esi] + gp[eax] * 4u;
        flags.minus(gp[esi], gp[eax], 4);
        this->store(0x2f477au, gp[esp] + 0x2cu, 4, gp[ecx]);
        gp[ecx] = this->read(0x2f477eu, gp[ecx] + 8u, 4);
        this->store(0x2f4781u, gp[esp] + 0x1cu, 4, gp[eax]);
        this->store(0x2f4785u, gp[esp] + 0x28u, 4, gp[ecx]);
        return !flags.zf;
    }

    bool filter_current_hit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f4790u, gp[esi], 4);
        gp[ecx] = this->read(0x2f4792u, gp[edi] + 4u, 4);
        gp[edx] = this->read(0x2f4795u, gp[ecx], 4);
        this->push(0x2f4797u, gp[eax]);
        gp[eax] = this->read(0x2f4798u, gp[ebp] + 0xcu, 4);
        this->push(0x2f479bu, gp[ebx]);
        this->push(0x2f479cu, gp[eax]);
        gp[eax] = this->read(0x2f479du, gp[ebp] + 8u, 4);
        this->push(0x2f47a0u, gp[eax]);
        this->push(0x2f47a1u, gp[edi]);
        gp[eax] = gp[esp] + 0x2fu;
        this->push(0x2f47a6u, gp[eax]);
        const auto filter_fn = this->read(0x2f47a7u, gp[edx] + logic::kVtableFilterEnabledOff, 4);
        this->call_routed(route, 0x2f47a7u, 0x2f47a9u, filter_fn);
        flags.minus(this->read(0x2f47a9u, gp[eax], 1), 0u, 1);
        return !flags.zf;
    }

    void dispatch_child_cast() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2f47aeu, gp[esi], 4);
        gp[edx] = this->read(0x2f47b0u, gp[ebx], 4);
        gp[eax] = gp[esp] + 0x260u;
        this->push(0x2f47b9u, gp[eax]);
        this->push(0x2f47bau, gp[ecx]);
        gp[ecx] = gp[ebx];
        const auto get_shape = this->read(0x2f47bdu, gp[edx] + logic::kVtableGetChildShapeOff, 4);
        this->call_routed(route, 0x2f47bdu, 0x2f47c0u, get_shape);
        gp[ecx] = this->read(0x2f47c0u, gp[esi], 4);
        this->store(0x2f47c2u, gp[esp] + 0x24u, 4, gp[ecx]);
        this->store(0x2f47c6u, gp[esp] + 0x20u, 4, gp[eax]);
        gp[edx] = this->read(0x2f47cau, gp[eax], 4);
        gp[ecx] = gp[eax];
        const auto get_type = this->read(0x2f47ceu, gp[edx] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f47ceu, 0x2f47d1u, get_type);
        gp[ecx] = this->read(0x2f47d1u, gp[esp] + 0x14u, 4);
        gp[edx] = this->read(0x2f47d5u, gp[edi], 4);
        gp[ecx] = flags.shift(gp[ecx], 5u, 4);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[eax] = this->read(0x2f47dcu, logic::kLinearCastTableOff + gp[edx] + gp[ecx] * 4u, 4);
        gp[ecx] = this->read(0x2f47e3u, gp[ebp] + 0x18u, 4);
        gp[edx] = this->read(0x2f47e6u, gp[ebp] + 0x14u, 4);
        this->push(0x2f47e9u, gp[ecx]);
        this->push(0x2f47eau, gp[edx]);
        gp[edx] = this->read(0x2f47ebu, gp[ebp] + 8u, 4);
        this->push(0x2f47eeu, gp[edi]);
        gp[ecx] = gp[esp] + 0x2cu;
        this->push(0x2f47f3u, gp[ecx]);
        this->push(0x2f47f4u, gp[edx]);
        this->call_routed(route, 0x2f47f5u, 0x2f47f7u, gp[eax]);
        gp[esp] = flags.plus(gp[esp], 0x14u, 4);
    }

    bool advance_hit_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f47fau, gp[esp] + 0x1cu, 4);
        gp[esi] = flags.plus(gp[esi], 4u, 4);
        flags.minus(gp[esi], gp[eax], 4);
        if (!flags.zf) return true;
        gp[esi] = this->read(0x2f4805u, gp[esp] + 0x50u, 4);
        return false;
    }

    bool finish_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        gp[ecx] = this->read(0x2f4809u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], this->read(0x2f480fu, logic::globals::kProfilerLimit, 4), 4);
        set_low_byte(gp[eax], flags.cf ? 1u : 0u);
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (!flags.zf) {
            this->store(0x2f481cu, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2f4822u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2f4824u, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[eax] = this->read(0x2f4828u, gp[esp] + 0x1cu, 4);
            this->store(0x2f482cu, gp[ecx] + 4u, 4, gp[eax]);
            gp[esi] = this->read(0x2f482fu, gp[esp] + 0x50u, 4);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2f4836u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[eax] = this->read(0x2f483cu, gp[esp] + 0x58u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x2f4842u, gp[esp] + 0x36cu, 4, 0xffffffffu);
        bool freed_heap = false;
        if (!flags.sf) {
            freed_heap = true;
            gp[ecx] = this->read(0x2f484fu, logic::globals::kAllocatorPtr, 4);
            gp[edx] = this->read(0x2f4855u, gp[ecx], 4);
            gp[eax] = flags.logic(gp[eax] & logic::kCapacityMask, 4);
            this->push(0x2f485cu, logic::kHeapFreeClassId);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            this->push(0x2f4861u, gp[eax]);
            this->push(0x2f4862u, gp[esi]);
            const auto free_fn = this->read(0x2f4863u, gp[edx] + logic::kVtableHeapFreeOff, 4);
            this->call_routed(route, 0x2f4863u, 0x2f4866u, free_fn);
        }
        gp[ecx] = this->read(0x2f4866u, gp[esp] + 0x364u, 4);
        gp[edi] = this->pop(0x2f486du);
        gp[esi] = this->pop(0x2f486eu);
        this->store(0x2f486fu, fs, 4, gp[ecx]);
        gp[ebx] = this->pop(0x2f4876u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f4879u);
        this->ret(0x2f487au, 0u);
        this->publish(0x2f487au);
        return freed_heap;
    }

    void run() {
        const auto outcome = logic::collision_query_bv_tree_linear_cast_stateless::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f4690u, 0x2f487au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_tree_linear_cast_stateless_detail
