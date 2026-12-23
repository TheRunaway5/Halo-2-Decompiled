#pragma once
// Boundary adapter for Havok SEH + collector wrapper, 2FC690
// (native_tu15_collision_query_wrap_collector_2fc150_systems.hpp).
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
// HALO2_REFERENCE_COLLISION_QUERY_WRAP_COLLECTOR_2FC150=1 restores the translated body.
// HALO2_VERIFY_COLLISION_QUERY_WRAP_COLLECTOR_2FC150=1 records the native run and replays the unmodified translated body.
#include "physics/collision/native_tu15_collision_query_wrap_collector_2fc150_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_collector_2fc150_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_collector_2fc150;
using Outcome = logic::collision_query_wrap_collector_2fc150::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_COLLECTOR_2FC150");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_COLLECTOR_2FC150");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap collector 2FC150"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void setup_collector_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2fc690u, 0xffffffffu);
        this->push(0x2fc692u, logic::kSehHandler);
        gp[eax] = this->read(0x2fc697u, fs, 4);
        this->push(0x2fc69du, gp[eax]);
        this->store(0x2fc69eu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x2fc6a8u, gp[esp] + 0x28u, 4);
        this->store(0x2fc6acu, gp[esp] + 4u, 4, logic::kEarlyOutFltMax);
        this->store(0x2fc6b4u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x2fc6bbu, gp[esp] + 8u, 4, gp[eax]);
        gp[edx] = this->read(0x2fc6bfu, gp[esp] + 0x24u, 4);
        gp[eax] = this->read(0x2fc6c3u, gp[esp] + 0x1cu, 4);
        gp[ecx] = gp[esp];
        this->push(0x2fc6cau, gp[ecx]);
        gp[ecx] = this->read(0x2fc6cbu, gp[esp] + 0x24u, 4);
        this->push(0x2fc6cfu, gp[edx]);
        this->push(0x2fc6d0u, gp[eax]);
        this->push(0x2fc6d1u, gp[ecx]);
        this->store(0x2fc6d2u, gp[esp] + 0x24u, 4, 0u);
        this->call(0x2fc6dau, 0x2fc6dfu, logic::kTarget, callee);
        gp[ecx] = this->read(0x2fc6dfu, gp[esp] + 0x1cu, 4);
        this->store(0x2fc6e3u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x2fc6edu, 0u);
        this->publish(0x2fc6edu);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_collector_2fc150::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x2fc690u, 0x2fc6edu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_wrap_collector_2fc150_detail
