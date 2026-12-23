#pragma once
// Boundary adapter for Havok SEH + collector wrapper, 2F1930
// (native_tu15_collision_query_wrap_collector_2f1590_systems.hpp).
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
// HALO2_REFERENCE_COLLISION_QUERY_WRAP_COLLECTOR_2F1590=1 restores the translated body.
// HALO2_VERIFY_COLLISION_QUERY_WRAP_COLLECTOR_2F1590=1 records the native run and replays the unmodified translated body.
#include "physics/collision/native_tu15_collision_query_wrap_collector_2f1590_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_collector_2f1590_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_collector_2f1590;
using Outcome = logic::collision_query_wrap_collector_2f1590::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_COLLECTOR_2F1590");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_COLLECTOR_2F1590");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap collector 2F1590"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void setup_collector_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2f1930u, 0xffffffffu);
        this->push(0x2f1932u, logic::kSehHandler);
        gp[eax] = this->read(0x2f1937u, fs, 4);
        this->push(0x2f193du, gp[eax]);
        this->store(0x2f193eu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x2f1948u, gp[esp] + 0x28u, 4);
        this->store(0x2f194cu, gp[esp] + 4u, 4, logic::kEarlyOutFltMax);
        this->store(0x2f1954u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x2f195bu, gp[esp] + 8u, 4, gp[eax]);
        gp[edx] = this->read(0x2f195fu, gp[esp] + 0x24u, 4);
        gp[eax] = this->read(0x2f1963u, gp[esp] + 0x1cu, 4);
        gp[ecx] = gp[esp];
        this->push(0x2f196au, gp[ecx]);
        gp[ecx] = this->read(0x2f196bu, gp[esp] + 0x24u, 4);
        this->push(0x2f196fu, gp[edx]);
        this->push(0x2f1970u, gp[eax]);
        this->push(0x2f1971u, gp[ecx]);
        this->store(0x2f1972u, gp[esp] + 0x24u, 4, 0u);
        this->call(0x2f197au, 0x2f197fu, logic::kTarget, callee);
        gp[ecx] = this->read(0x2f197fu, gp[esp] + 0x1cu, 4);
        this->store(0x2f1983u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x2f198du, 0u);
        this->publish(0x2f198du);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_collector_2f1590::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x2f1930u, 0x2f198du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_wrap_collector_2f1590_detail
