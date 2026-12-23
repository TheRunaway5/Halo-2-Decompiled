#pragma once
// Boundary adapter for Havok SEH + collector + child cdBody wrapper to 2F4880, 303E20.
// ABI: __stdcall(bodyA, bodyB, input, output), RET 16.
#include "physics/collision/native_tu15_collision_query_wrap_cd_body_2f4880_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_cd_body_2f4880_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_cd_body_2f4880;
using Outcome = logic::collision_query_wrap_cd_body_2f4880::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_CD_BODY_2F4880");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_CD_BODY_2F4880");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap cdBody 2F4880"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void setup_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x303e20u, 0xffffffffu);
        this->push(0x303e22u, logic::kSehHandler);
        gp[eax] = this->read(0x303e27u, fs, 4);
        this->push(0x303e2du, gp[eax]);
        this->store(0x303e2eu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x303e38u, gp[esp] + 0x38u, 4);
        this->store(0x303e3cu, gp[esp] + 4u, 4, logic::kEarlyOutFltMax);
        this->store(0x303e44u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x303e4bu, gp[esp] + 8u, 4, gp[eax]);
        gp[eax] = this->read(0x303e4fu, gp[esp] + 0x2cu, 4);
        gp[edx] = this->read(0x303e53u, gp[eax] + 8u, 4);
        this->store(0x303e56u, gp[esp] + 0x14u, 4, gp[edx]);
        gp[edx] = this->read(0x303e5au, gp[eax], 4);
        this->store(0x303e5cu, gp[esp] + 0x18u, 4, gp[eax]);
        gp[edx] = this->read(0x303e60u, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x303e63u, gp[eax] + 4u, 4);
        this->store(0x303e66u, gp[esp] + 0xcu, 4, gp[edx]);
        this->store(0x303e6au, gp[esp] + 0x10u, 4, gp[eax]);
        gp[eax] = this->read(0x303e6eu, gp[esp] + 0x34u, 4);
        gp[edx] = gp[esp];
        this->push(0x303e75u, gp[edx]);
        this->push(0x303e76u, gp[eax]);
        gp[eax] = this->read(0x303e77u, gp[esp] + 0x38u, 4);
        gp[edx] = gp[esp] + 0x14u;
        this->push(0x303e7fu, gp[edx]);
        this->push(0x303e80u, gp[eax]);
        this->store(0x303e81u, gp[esp] + 0x34u, 4, 0u);
        this->call(0x303e89u, 0x303e8eu, logic::kTarget, callee);
        gp[ecx] = this->read(0x303e8eu, gp[esp] + 0x1cu, 4);
        this->store(0x303e92u, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x303e9cu, 16u);
        this->publish(0x303e9cu);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_cd_body_2f4880::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x303e20u, 0x303e9cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_wrap_cd_body_2f4880_detail
