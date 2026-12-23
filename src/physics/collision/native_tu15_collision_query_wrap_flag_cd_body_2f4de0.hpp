#pragma once
// Boundary adapter for Havok SEH + flag collector + child cdBody wrapper to 2F4DE0, 304C90.
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
#include "physics/collision/native_tu15_collision_query_wrap_flag_cd_body_2f4de0_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_flag_cd_body_2f4de0_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_flag_cd_body_2f4de0;
using Outcome = logic::collision_query_wrap_flag_cd_body_2f4de0::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_FLAG_CD_BODY_2F4DE0");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_FLAG_CD_BODY_2F4DE0");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap flag cdBody 2F4DE0"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void setup_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x304c90u, 0xffffffffu);
        this->push(0x304c92u, logic::kSehHandler);
        gp[eax] = this->read(0x304c97u, fs, 4);
        this->push(0x304c9du, gp[eax]);
        this->store(0x304c9eu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x304ca8u, gp[esp] + 0x38u, 4);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->store(0x304caeu, gp[esp] + 4u, 1, gp[eax] & 0xffu);
        this->store(0x304cb2u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x304cb9u, gp[esp] + 8u, 4, gp[ecx]);
        this->store(0x304cbdu, gp[esp] + 0x24u, 4, gp[eax]);
        gp[eax] = this->read(0x304cc1u, gp[esp] + 0x2cu, 4);
        gp[edx] = this->read(0x304cc5u, gp[eax] + 8u, 4);
        gp[ecx] = this->read(0x304cc8u, gp[eax], 4);
        this->store(0x304ccau, gp[esp] + 0x18u, 4, gp[eax]);
        this->store(0x304cceu, gp[esp] + 0x14u, 4, gp[edx]);
        gp[edx] = this->read(0x304cd2u, gp[eax] + 4u, 4);
        gp[ecx] = this->read(0x304cd5u, gp[ecx] + 0xcu, 4);
        gp[eax] = gp[esp];
        this->push(0x304cdbu, gp[eax]);
        gp[eax] = this->read(0x304cdcu, gp[esp] + 0x34u, 4);
        this->store(0x304ce0u, gp[esp] + 0x10u, 4, gp[ecx]);
        gp[ecx] = this->read(0x304ce4u, gp[esp] + 0x38u, 4);
        this->store(0x304ce8u, gp[esp] + 0x14u, 4, gp[edx]);
        this->push(0x304cecu, gp[ecx]);
        gp[edx] = gp[esp] + 0x14u;
        this->push(0x304cf1u, gp[edx]);
        this->push(0x304cf2u, gp[eax]);
        this->call(0x304cf3u, 0x304cf8u, logic::kTarget, callee);
        gp[ecx] = this->read(0x304cf8u, gp[esp] + 0x2cu, 4);
        this->store(0x304cfcu, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x304d06u, 0u);
        this->publish(0x304d06u);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_flag_cd_body_2f4de0::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x304c90u, 0x304d06u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_wrap_flag_cd_body_2f4de0_detail
