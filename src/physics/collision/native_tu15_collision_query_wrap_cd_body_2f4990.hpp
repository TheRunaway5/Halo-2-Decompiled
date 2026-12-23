#pragma once
// Boundary adapter for Havok SEH + collector + child cdBody wrapper to 2F4990, 3039B0.
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
#include "physics/collision/native_tu15_collision_query_wrap_cd_body_2f4990_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_cd_body_2f4990_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_cd_body_2f4990;
using Outcome = logic::collision_query_wrap_cd_body_2f4990::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_CD_BODY_2F4990");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_CD_BODY_2F4990");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap cdBody 2F4990"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void setup_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x3039b0u, 0xffffffffu);
        this->push(0x3039b2u, logic::kSehHandler);
        gp[eax] = this->read(0x3039b7u, fs, 4);
        this->push(0x3039bdu, gp[eax]);
        this->store(0x3039beu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x3039c8u, gp[esp] + 0x38u, 4);
        this->store(0x3039ccu, gp[esp] + 4u, 4, logic::kEarlyOutFltMax);
        this->store(0x3039d4u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x3039dbu, gp[esp] + 8u, 4, gp[eax]);
        gp[eax] = this->read(0x3039dfu, gp[esp] + 0x2cu, 4);
        gp[ecx] = this->read(0x3039e3u, gp[eax] + 8u, 4);
        gp[edx] = this->read(0x3039e6u, gp[eax], 4);
        this->store(0x3039e8u, gp[esp] + 0x14u, 4, gp[ecx]);
        this->store(0x3039ecu, gp[esp] + 0x18u, 4, gp[eax]);
        gp[ecx] = this->read(0x3039f0u, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x3039f3u, gp[eax] + 4u, 4);
        gp[edx] = this->read(0x3039f6u, gp[esp] + 0x34u, 4);
        this->store(0x3039fau, gp[esp] + 0xcu, 4, gp[ecx]);
        gp[ecx] = gp[esp];
        this->push(0x303a01u, gp[ecx]);
        gp[ecx] = this->read(0x303a02u, gp[esp] + 0x34u, 4);
        this->store(0x303a06u, gp[esp] + 0x14u, 4, gp[eax]);
        this->push(0x303a0au, gp[edx]);
        gp[eax] = gp[esp] + 0x14u;
        this->push(0x303a0fu, gp[eax]);
        this->push(0x303a10u, gp[ecx]);
        this->store(0x303a11u, gp[esp] + 0x34u, 4, 0u);
        this->call_routed(route, 0x303a19u, 0x303a1eu, logic::kTarget);
        gp[ecx] = this->read(0x303a1eu, gp[esp] + 0x2cu, 4);
        this->store(0x303a22u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x303a2cu, 0u);
        this->publish(0x303a2cu);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_cd_body_2f4990::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x3039b0u, 0x303a2cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_wrap_cd_body_2f4990_detail
