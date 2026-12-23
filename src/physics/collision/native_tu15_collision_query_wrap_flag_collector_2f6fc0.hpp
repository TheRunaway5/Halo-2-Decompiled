#pragma once
// Boundary adapter for Havok SEH + flag collector wrapper, 2F70D0
// (native_tu15_collision_query_wrap_flag_collector_2f6fc0_systems.hpp).
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
// HALO2_REFERENCE_COLLISION_QUERY_WRAP_FLAG_COLLECTOR_2F6FC0=1 restores the translated body.
// HALO2_VERIFY_COLLISION_QUERY_WRAP_FLAG_COLLECTOR_2F6FC0=1 records the native run and replays the unmodified translated body.
#include "physics/collision/native_tu15_collision_query_wrap_flag_collector_2f6fc0_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_flag_collector_2f6fc0_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_flag_collector_2f6fc0;
using Outcome = logic::collision_query_wrap_flag_collector_2f6fc0::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_FLAG_COLLECTOR_2F6FC0");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_FLAG_COLLECTOR_2F6FC0");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap flag collector 2F6FC0"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void setup_flag_collector_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x2f70d0u, 0xffffffffu);
        this->push(0x2f70d2u, logic::kSehHandler);
        gp[eax] = this->read(0x2f70d7u, fs, 4);
        this->push(0x2f70ddu, gp[eax]);
        this->store(0x2f70deu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x2f70e8u, gp[esp] + 0x28u, 4);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->store(0x2f70eeu, gp[esp] + 4u, 1, gp[eax] & 0xffu);
        this->store(0x2f70f2u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x2f70f9u, gp[esp] + 8u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2f70fdu, gp[esp] + 0x1cu, 4);
        gp[edx] = gp[esp];
        this->push(0x2f7104u, gp[edx]);
        gp[edx] = this->read(0x2f7105u, gp[esp] + 0x24u, 4);
        this->store(0x2f7109u, gp[esp] + 0x18u, 4, gp[eax]);
        gp[eax] = this->read(0x2f710du, gp[esp] + 0x28u, 4);
        this->push(0x2f7111u, gp[eax]);
        this->push(0x2f7112u, gp[ecx]);
        this->push(0x2f7113u, gp[edx]);
        this->call_routed(callee, 0x2f7114u, 0x2f7119u, logic::kTarget);
        gp[ecx] = this->read(0x2f7119u, gp[esp] + 0x1cu, 4);
        this->store(0x2f711du, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x2f7127u, 0u);
        this->publish(0x2f7127u);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_flag_collector_2f6fc0::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x2f70d0u, 0x2f7127u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_wrap_flag_collector_2f6fc0_detail
