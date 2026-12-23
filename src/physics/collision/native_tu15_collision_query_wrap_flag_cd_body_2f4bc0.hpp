#pragma once
// Boundary adapter for Havok SEH + flag collector + child cdBody wrapper to 2F4BC0, 303DA0.
// ABI: __stdcall(bodyA, bodyB, input, output), RET 16.
#include "physics/collision/native_tu15_collision_query_wrap_flag_cd_body_2f4bc0_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_flag_cd_body_2f4bc0_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_flag_cd_body_2f4bc0;
using Outcome = logic::collision_query_wrap_flag_cd_body_2f4bc0::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_FLAG_CD_BODY_2F4BC0");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_FLAG_CD_BODY_2F4BC0");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap flag cdBody 2F4BC0"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void setup_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x303da0u, 0xffffffffu);
        this->push(0x303da2u, logic::kSehHandler);
        gp[eax] = this->read(0x303da7u, fs, 4);
        this->push(0x303dadu, gp[eax]);
        this->store(0x303daeu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[edx] = this->read(0x303db8u, gp[esp] + 0x38u, 4);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->store(0x303dbeu, gp[esp] + 4u, 1, gp[eax] & 0xffu);
        this->store(0x303dc2u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x303dc9u, gp[esp] + 8u, 4, gp[edx]);
        this->store(0x303dcdu, gp[esp] + 0x24u, 4, gp[eax]);
        gp[eax] = this->read(0x303dd1u, gp[esp] + 0x2cu, 4);
        gp[edx] = this->read(0x303dd5u, gp[eax] + 8u, 4);
        this->store(0x303dd8u, gp[esp] + 0x14u, 4, gp[edx]);
        gp[edx] = this->read(0x303ddcu, gp[eax], 4);
        this->store(0x303ddeu, gp[esp] + 0x18u, 4, gp[eax]);
        gp[edx] = this->read(0x303de2u, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x303de5u, gp[eax] + 4u, 4);
        this->store(0x303de8u, gp[esp] + 0xcu, 4, gp[edx]);
        this->store(0x303decu, gp[esp] + 0x10u, 4, gp[eax]);
        gp[eax] = this->read(0x303df0u, gp[esp] + 0x34u, 4);
        gp[edx] = gp[esp];
        this->push(0x303df7u, gp[edx]);
        this->push(0x303df8u, gp[eax]);
        gp[eax] = this->read(0x303df9u, gp[esp] + 0x38u, 4);
        gp[edx] = gp[esp] + 0x14u;
        this->push(0x303e01u, gp[edx]);
        this->push(0x303e02u, gp[eax]);
        this->call_routed(route, 0x303e03u, 0x303e08u, logic::kTarget);
        gp[ecx] = this->read(0x303e08u, gp[esp] + 0x1cu, 4);
        this->store(0x303e0cu, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x303e16u, 16u);
        this->publish(0x303e16u);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_flag_cd_body_2f4bc0::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x303da0u, 0x303e16u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_wrap_flag_cd_body_2f4bc0_detail
