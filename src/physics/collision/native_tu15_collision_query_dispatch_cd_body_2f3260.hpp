#pragma once
// Boundary adapter for Havok child cdBody wrapper dispatch to 2F3260, 303EA0
// (native_tu15_collision_query_dispatch_cd_body_2f3260_systems.hpp).
// ABI: __stdcall(bodyA, bodyB, collector), RET 12.
// HALO2_REFERENCE_COLLISION_QUERY_DISPATCH_CD_BODY_2F3260=1 restores the translated body.
// HALO2_VERIFY_COLLISION_QUERY_DISPATCH_CD_BODY_2F3260=1 records the native run and
// replays the unmodified translated body against it.
#include "physics/collision/native_tu15_collision_query_dispatch_cd_body_2f3260_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_dispatch_cd_body_2f3260_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_dispatch_cd_body_2f3260;
using Outcome = logic::collision_query_dispatch_cd_body_2f3260::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_DISPATCH_CD_BODY_2F3260");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_DISPATCH_CD_BODY_2F3260");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query dispatch cdBody 2F3260"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void build_child_cd_body_and_invoke() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x303ea3u, gp[esp] + 0x14u, 4);
        gp[edx] = this->read(0x303ea7u, gp[eax] + 8u, 4);
        this->store(0x303eaau, gp[esp] + 8u, 4, gp[edx]);
        gp[edx] = this->read(0x303eaeu, gp[eax], 4);
        this->store(0x303eb0u, gp[esp] + 0xcu, 4, gp[eax]);
        gp[edx] = this->read(0x303eb4u, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x303eb7u, gp[eax] + 4u, 4);
        this->store(0x303ebau, gp[esp], 4, gp[edx]);
        gp[edx] = this->read(0x303ebdu, gp[esp] + 0x1cu, 4);
        this->push(0x303ec1u, gp[edx]);
        gp[edx] = this->read(0x303ec2u, gp[esp] + 0x1cu, 4);
        this->store(0x303ec6u, gp[esp] + 8u, 4, gp[eax]);
        gp[eax] = gp[esp] + 4u;
        this->push(0x303eceu, gp[eax]);
        this->push(0x303ecfu, gp[edx]);
        this->call(0x303ed0u, 0x303ed5u, logic::kChildCastTarget, callee);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        this->ret(0x303ed8u, 12u);
        this->publish(0x303ed8u);
    }

    void run() {
        const auto outcome = logic::collision_query_dispatch_cd_body_2f3260::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x303ea0u, 0x303ed8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_dispatch_cd_body_2f3260_detail
