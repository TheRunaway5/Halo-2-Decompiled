#pragma once
// Boundary adapter for Havok linear-cast body-swap wrapper to 2F4580, 303F80.
// ABI: __thiscall(this=ECX, bodyA, bodyB, input, castCollector, startCollector), RET 20.
#include "physics/collision/native_tu15_collision_query_linear_cast_swap_wrapper_2f4580_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_linear_cast_swap_wrapper_2f4580_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_linear_cast_swap_wrapper_2f4580;
using Outcome = logic::collision_query_linear_cast_swap_wrapper_2f4580::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_LINEAR_CAST_SWAP_WRAPPER_2F4580");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_LINEAR_CAST_SWAP_WRAPPER_2F4580");
    return v;
}
enum Branch : unsigned {
    with_start_collector,
    without_start_collector,
    branch_count,
};
static_assert(unsigned(Outcome::without_start_collector) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query linear cast swap wrapper 2F4580"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    bool prologue_and_setup_input() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x303f80u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        this->push(0x303f86u, 0xffffffffu);
        this->push(0x303f88u, logic::kSehHandler);
        gp[eax] = this->read(0x303f8du, fs, 4);
        this->push(0x303f93u, gp[eax]);
        this->store(0x303f94u, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x303fa1u, gp[ebp] + 0x10u, 4);
        this->s.xmm[0] = this->read_vector(0x303fa4u, gp[eax] + 0x10u);
        this->s.xmm[1] = this->read_vector(0x303fa8u, logic::globals::kNegateMask);
        this->push(0x303fafu, gp[esi]);
        gp[edx] = gp[eax];
        gp[esi] = this->read(0x303fb2u, gp[edx], 4);
        this->store(0x303fb4u, gp[esp] + 0x20u, 4, gp[esi]);
        gp[esi] = this->read(0x303fb8u, gp[edx] + 4u, 4);
        this->store(0x303fbbu, gp[esp] + 0x24u, 4, gp[esi]);
        gp[esi] = this->read(0x303fbfu, gp[edx] + 8u, 4);
        gp[edx] = this->read(0x303fc2u, gp[edx] + 0xcu, 4);
        this->store(0x303fc5u, gp[esp] + 0x2cu, 4, gp[edx]);
        gp[edx] = this->read(0x303fc9u, gp[eax] + 0x20u, 4);
        this->store(0x303fccu, gp[esp] + 0x40u, 4, gp[edx]);
        gp[edx] = this->read(0x303fd0u, gp[eax] + 0x24u, 4);
        gp[eax] = this->read(0x303fd3u, gp[ebp] + 0x14u, 4);
        this->store(0x303fd6u, gp[esp] + 0x44u, 4, gp[edx]);
        this->s.xmm[2] = this->s.xmm[0];
        gp[edx] = logic::kSwappedCollectorVtable;
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[1]);
        this->store(0x303fe5u, gp[esp] + 0x28u, 4, gp[esi]);
        this->store_vector(0x303fe9u, gp[esp] + 0x30u, this->s.xmm[2]);
        this->store(0x303feeu, gp[esp] + 0x54u, 4, logic::kEarlyOutFltMax);
        this->store(0x303ff6u, gp[esp] + 0x50u, 4, gp[edx]);
        this->store_vector(0x303ffau, gp[esp] + 0x60u, this->s.xmm[0]);
        this->store(0x303fffu, gp[esp] + 0x70u, 4, gp[eax]);
        gp[eax] = this->read(0x304003u, gp[ebp] + 0x18u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x304008u, gp[esp] + 0xbcu, 4, 0u);
        return !flags.zf;
    }

    void prepare_with_start_collector() {
        auto &gp = this->gp;
        this->store(0x304015u, gp[esp] + 0x84u, 4, logic::kEarlyOutFltMax);
        this->store(0x304020u, gp[esp] + 0x80u, 4, gp[edx]);
        this->store_vector(0x304027u, gp[esp] + 0x90u, this->s.xmm[0]);
        this->store(0x30402fu, gp[esp] + 0xa0u, 4, gp[eax]);
        gp[eax] = this->read(0x304036u, gp[ebp] + 8u, 4);
        gp[edx] = this->read(0x304039u, gp[eax] + 8u, 4);
        this->store(0x30403cu, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = this->read(0x304040u, gp[eax], 4);
        this->store(0x304042u, gp[esp] + 0x1cu, 4, gp[eax]);
        gp[edx] = this->read(0x304046u, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x304049u, gp[eax] + 4u, 4);
        this->store(0x30404cu, gp[esp] + 0x10u, 4, gp[edx]);
        gp[edx] = gp[esp] + 0x80u;
        this->push(0x304057u, gp[edx]);
        this->store(0x304058u, gp[esp] + 0x18u, 4, gp[eax]);
        gp[eax] = gp[esp] + 0x54u;
        this->push(0x304060u, gp[eax]);
        gp[edx] = gp[esp] + 0x28u;
        this->push(0x304065u, gp[edx]);
        gp[edx] = this->read(0x304066u, gp[ebp] + 0xcu, 4);
        gp[eax] = gp[esp] + 0x1cu;
        this->push(0x30406du, gp[eax]);
        this->store(0x30406eu, gp[esp] + 0xccu, 1, 1u);
        this->push(0x304076u, gp[edx]);
    }

    void prepare_without_start_collector() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x304079u, gp[ebp] + 8u, 4);
        gp[edx] = this->read(0x30407cu, gp[eax] + 8u, 4);
        this->store(0x30407fu, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = this->read(0x304083u, gp[eax], 4);
        this->store(0x304085u, gp[esp] + 0x1cu, 4, gp[eax]);
        gp[edx] = this->read(0x304089u, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x30408cu, gp[eax] + 4u, 4);
        this->push(0x30408fu, 0u);
        this->store(0x304091u, gp[esp] + 0x14u, 4, gp[edx]);
        gp[edx] = gp[esp] + 0x54u;
        this->push(0x304099u, gp[edx]);
        this->store(0x30409au, gp[esp] + 0x1cu, 4, gp[eax]);
        gp[eax] = gp[esp] + 0x28u;
        this->push(0x3040a2u, gp[eax]);
        gp[eax] = this->read(0x3040a3u, gp[ebp] + 0xcu, 4);
        gp[edx] = gp[esp] + 0x1cu;
        this->push(0x3040aau, gp[edx]);
        this->push(0x3040abu, gp[eax]);
    }

    void invoke_and_epilogue() {
        auto &gp = this->gp;
        const auto fs = this->s.fs_base;
        this->call(0x3040acu, 0x3040b1u, logic::kTarget, callee);
        gp[ecx] = this->read(0x3040b1u, gp[esp] + 0xb4u, 4);
        this->store(0x3040b8u, fs, 4, gp[ecx]);
        gp[esi] = this->pop(0x3040bfu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x3040c2u);
        this->ret(0x3040c3u, 20u);
        this->publish(0x3040c3u);
    }

    void run() {
        const auto outcome = logic::collision_query_linear_cast_swap_wrapper_2f4580::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x303f80u, 0x3040c3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_linear_cast_swap_wrapper_2f4580_detail
