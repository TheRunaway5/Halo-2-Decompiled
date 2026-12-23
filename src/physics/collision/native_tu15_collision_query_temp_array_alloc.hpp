#pragma once
// Boundary adapter for Havok hkLocalArray stack allocator constructor, 2EBBE0
// (native_tu15_collision_query_temp_array_alloc_systems.hpp).
// ABI: __thiscall(this=ECX, byte_capacity), returns this in EAX, RET 4.
#include "physics/collision/native_tu15_collision_query_temp_array_alloc_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_temp_array_alloc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_temp_array_alloc;
using Outcome = logic::collision_query_temp_array_alloc::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_TEMP_ARRAY_ALLOC");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_TEMP_ARRAY_ALLOC");
    return v;
}
enum Branch : unsigned {
    fast_stack_alloc,
    fallback_virtual_alloc,
    branch_count,
};
static_assert(unsigned(Outcome::fallback_virtual_alloc) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query temp array alloc"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void setup_array_header() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2ebbe0u, 0xffffffffu);
        this->push(0x2ebbe2u, logic::kSehHandler);
        gp[eax] = this->read(0x2ebbe7u, fs, 4);
        this->push(0x2ebbedu, gp[eax]);
        this->store(0x2ebbeeu, fs, 4, gp[esp]);
        this->push(0x2ebbf5u, gp[ecx]);
        this->push(0x2ebbf6u, gp[ebx]);
        this->push(0x2ebbf7u, gp[esi]);
        gp[esi] = gp[ecx];
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->store(0x2ebbfcu, gp[esp] + 8u, 4, gp[esi]);
        this->store(0x2ebc00u, gp[esi], 4, gp[eax]);
        this->store(0x2ebc02u, gp[esi] + 4u, 4, gp[eax]);
        this->store(0x2ebc05u, gp[esi] + 8u, 4, logic::kDontDeallocateFlag);
        gp[ebx] = this->read(0x2ebc0cu, gp[esp] + 0x1cu, 4);
        gp[ecx] = this->read(0x2ebc10u, logic::globals::kAllocatorPtr, 4);
        gp[edx] = this->read(0x2ebc16u, gp[ecx] + 0xcu, 4);
        this->store(0x2ebc19u, gp[esp] + 0x14u, 4, gp[eax]);
        gp[eax] = gp[ebx] + logic::kAlignRound;
        gp[eax] = flags.logic(gp[eax] & logic::kAlignMask, 4);
        flags.minus(gp[eax], gp[edx], 4);
    }

    bool allocate_buffer() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        if (flags.zf || (flags.sf != flags.of)) {
            this->push(0x2ebc2fu, gp[ebp]);
            this->push(0x2ebc30u, gp[edi]);
            gp[edi] = this->read(0x2ebc31u, gp[ecx] + 8u, 4);
            gp[ebp] = gp[edi] + gp[eax];
            gp[edx] = flags.minus(gp[edx], gp[eax], 4);
            gp[eax] = gp[edi];
            gp[edi] = this->pop(0x2ebc3bu);
            this->store(0x2ebc3cu, gp[ecx] + 8u, 4, gp[ebp]);
            this->store(0x2ebc3fu, gp[ecx] + 0xcu, 4, gp[edx]);
            gp[ebp] = this->pop(0x2ebc42u);
            return true;
        }
        gp[edx] = this->read(0x2ebc27u, gp[ecx], 4);
        this->push(0x2ebc29u, gp[eax]);
        const auto vfn = this->read(0x2ebc2au, gp[edx] + logic::kVtableFallbackAllocOff, 4);
        this->call_routed(route, 0x2ebc2au, 0x2ebc2du, vfn);
        return false;
    }

    void commit_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        gp[ecx] = gp[ebx];
        this->store(0x2ebc45u, gp[esi], 4, gp[eax]);
        gp[ecx] = flags.logic(gp[ecx] | logic::kDontDeallocateFlag, 4);
        this->store(0x2ebc4du, gp[esi] + 0xcu, 4, gp[eax]);
        this->store(0x2ebc50u, gp[esi] + 8u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2ebc53u, gp[esp] + 0xcu, 4);
        this->store(0x2ebc57u, gp[esi] + 0x10u, 4, gp[ebx]);
        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x2ebc5cu);
        gp[ebx] = this->pop(0x2ebc5du);
        this->store(0x2ebc5eu, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        this->ret(0x2ebc68u, 4u);
        this->publish(0x2ebc68u);
    }

    void run() {
        const auto outcome = logic::collision_query_temp_array_alloc::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2ebbe0u, 0x2ebc68u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_temp_array_alloc_detail
