#pragma once
// Boundary adapter for Havok hkLocalArray destructor, 2EBC70
// (native_tu15_collision_query_temp_array_free_systems.hpp).
// ABI: __thiscall(this=ECX), RET 0.
#include "physics/collision/native_tu15_collision_query_temp_array_free_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_temp_array_free_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_temp_array_free;
using Outcome = logic::collision_query_temp_array_free::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_TEMP_ARRAY_FREE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_TEMP_ARRAY_FREE");
    return v;
}
enum Branch : unsigned {
    zero_size_no_heap,
    fast_unwind_no_heap,
    virtual_unwind_no_heap,
    fast_unwind_with_heap,
    virtual_unwind_with_heap,
    branch_count,
};
static_assert(unsigned(Outcome::virtual_unwind_with_heap) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query temp array free"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool prologue_and_align_size() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2ebc70u, 0xffffffffu);
        this->push(0x2ebc72u, logic::kSehHandler);
        gp[eax] = this->read(0x2ebc77u, fs, 4);
        this->push(0x2ebc7du, gp[eax]);
        this->store(0x2ebc7eu, fs, 4, gp[esp]);
        this->push(0x2ebc85u, gp[ecx]);
        this->push(0x2ebc86u, gp[esi]);
        gp[esi] = gp[ecx];
        this->push(0x2ebc89u, gp[edi]);
        this->store(0x2ebc8au, gp[esp] + 8u, 4, gp[esi]);
        gp[eax] = this->read(0x2ebc8eu, gp[esi] + 0x10u, 4);
        gp[edx] = this->read(0x2ebc91u, gp[esi] + 0xcu, 4);
        gp[ecx] = this->read(0x2ebc94u, logic::globals::kAllocatorPtr, 4);
        gp[eax] = flags.plus(gp[eax], logic::kAlignRound, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kAlignMask, 4);
        this->store(0x2ebca0u, gp[esp] + 0x14u, 4, 0u);
        return !flags.zf;
    }

    bool should_virtual_unwind() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = this->read(0x2ebcaau, gp[ecx] + 0x14u, 4);
        flags.minus(gp[edx], gp[edi], 4);
        if (flags.zf) return true;
        flags.logic(gp[edi] & gp[edi], 4);
        return flags.zf;
    }

    void virtual_stack_unwind() {
        auto &gp = this->gp;
        gp[edi] = this->read(0x2ebcb5u, gp[ecx], 4);
        this->push(0x2ebcb7u, gp[eax]);
        this->push(0x2ebcb8u, gp[edx]);
        const auto vfn = this->read(0x2ebcb9u, gp[edi] + logic::kVtableStackFreeOff, 4);
        this->call_routed(route, 0x2ebcb9u, 0x2ebcbcu, vfn);
    }

    void fast_stack_unwind() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = this->read(0x2ebcbeu, gp[ecx] + 8u, 4);
        gp[edx] = this->read(0x2ebcc1u, gp[ecx] + 0xcu, 4);
        gp[edi] = flags.minus(gp[edi], gp[eax], 4);
        gp[edx] = flags.plus(gp[edx], gp[eax], 4);
        this->store(0x2ebcc8u, gp[ecx] + 8u, 4, gp[edi]);
        this->store(0x2ebccbu, gp[ecx] + 0xcu, 4, gp[edx]);
    }

    bool maybe_free_heap_buffer() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2ebcceu, gp[esi] + 8u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x2ebcd3u, gp[esp] + 0x14u, 4, 0xffffffffu);
        if (flags.sf) return false;
        gp[ecx] = this->read(0x2ebcddu, logic::globals::kAllocatorPtr, 4);
        gp[edx] = this->read(0x2ebce3u, gp[ecx], 4);
        this->push(0x2ebce5u, logic::kHeapFreeClassId);
        gp[eax] = flags.logic(gp[eax] & logic::kCapacityMask, 4);
        this->push(0x2ebcecu, gp[eax]);
        gp[eax] = this->read(0x2ebcedu, gp[esi], 4);
        this->push(0x2ebcefu, gp[eax]);
        const auto vfn = this->read(0x2ebcf0u, gp[edx] + logic::kVtableHeapFreeOff, 4);
        this->call_routed(route, 0x2ebcf0u, 0x2ebcf3u, vfn);
        return true;
    }

    void epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        gp[ecx] = this->read(0x2ebcf3u, gp[esp] + 0xcu, 4);
        gp[edi] = this->pop(0x2ebcf7u);
        gp[esi] = this->pop(0x2ebcf8u);
        this->store(0x2ebcf9u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        this->ret(0x2ebd03u, 0u);
        this->publish(0x2ebd03u);
    }

    void run() {
        const auto outcome = logic::collision_query_temp_array_free::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2ebc70u, 0x2ebd03u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_temp_array_free_detail
