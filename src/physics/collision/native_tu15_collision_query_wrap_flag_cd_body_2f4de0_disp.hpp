#pragma once
// Boundary adapter for Havok SEH + flag collector + child cdBody wrapper to 2F4DE0, 303930.
// ABI: __cdecl(bodyA, bodyB, input, output), RET 0.
#include "physics/collision/native_tu15_collision_query_wrap_flag_cd_body_2f4de0_disp_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_wrap_flag_cd_body_2f4de0_disp_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_wrap_flag_cd_body_2f4de0_disp;
using Outcome = logic::collision_query_wrap_flag_cd_body_2f4de0_disp::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_WRAP_FLAG_CD_BODY_2F4DE0_DISP");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_WRAP_FLAG_CD_BODY_2F4DE0_DISP");
    return v;
}
enum Branch : unsigned {
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query wrap flag cdBody 2F4DE0 disp"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void setup_and_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x303930u, 0xffffffffu);
        this->push(0x303932u, logic::kSehHandler);
        gp[eax] = this->read(0x303937u, fs, 4);
        this->push(0x30393du, gp[eax]);
        this->store(0x30393eu, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[ecx] = this->read(0x303948u, gp[esp] + 0x38u, 4);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->store(0x30394eu, gp[esp] + 4u, 1, gp[eax] & 0xffu);
        this->store(0x303952u, gp[esp], 4, logic::kCollectorVtable);
        this->store(0x303959u, gp[esp] + 8u, 4, gp[ecx]);
        this->store(0x30395du, gp[esp] + 0x24u, 4, gp[eax]);
        gp[eax] = this->read(0x303961u, gp[esp] + 0x2cu, 4);
        gp[edx] = this->read(0x303965u, gp[eax] + 8u, 4);
        gp[ecx] = this->read(0x303968u, gp[eax], 4);
        this->store(0x30396au, gp[esp] + 0x18u, 4, gp[eax]);
        this->store(0x30396eu, gp[esp] + 0x14u, 4, gp[edx]);
        gp[edx] = this->read(0x303972u, gp[eax] + 4u, 4);
        gp[ecx] = this->read(0x303975u, gp[ecx] + 0xcu, 4);
        gp[eax] = gp[esp];
        this->push(0x30397bu, gp[eax]);
        gp[eax] = this->read(0x30397cu, gp[esp] + 0x34u, 4);
        this->store(0x303980u, gp[esp] + 0x10u, 4, gp[ecx]);
        gp[ecx] = this->read(0x303984u, gp[esp] + 0x38u, 4);
        this->store(0x303988u, gp[esp] + 0x14u, 4, gp[edx]);
        this->push(0x30398cu, gp[ecx]);
        gp[edx] = gp[esp] + 0x14u;
        this->push(0x303991u, gp[edx]);
        this->push(0x303992u, gp[eax]);
        this->call_routed(callee, 0x303993u, 0x303998u, logic::kTarget);
        gp[ecx] = this->read(0x303998u, gp[esp] + 0x2cu, 4);
        this->store(0x30399cu, fs, 4, gp[ecx]);
        gp[esp] = flags.plus(gp[esp], logic::kCleanupBytes, 4);
        this->ret(0x3039a6u, 0u);
        this->publish(0x3039a6u);
    }

    void run() {
        const auto outcome = logic::collision_query_wrap_flag_cd_body_2f4de0_disp::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x303930u, 0x3039a6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_wrap_flag_cd_body_2f4de0_disp_detail
