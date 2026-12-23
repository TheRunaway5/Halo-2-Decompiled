#pragma once
// Boundary adapter for Havok linear-cast body-swap wrapper to 2F4690, 303A30.
// ABI: __cdecl(bodyA, bodyB, input, castCollector, startCollector), RET 0.
#include "physics/collision/native_tu15_collision_query_linear_cast_swap_wrapper_2f4690_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_linear_cast_swap_wrapper_2f4690_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_linear_cast_swap_wrapper_2f4690;
using Outcome = logic::collision_query_linear_cast_swap_wrapper_2f4690::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_LINEAR_CAST_SWAP_WRAPPER_2F4690");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_LINEAR_CAST_SWAP_WRAPPER_2F4690");
    return v;
}
enum Branch : unsigned {
    with_start_collector,
    without_start_collector,
    branch_count,
};
static_assert(unsigned(Outcome::without_start_collector) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query linear cast swap wrapper 2F4690"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    bool prologue_and_setup_input() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->push(0x303a30u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        this->push(0x303a36u, 0xffffffffu);
        this->push(0x303a38u, logic::kSehHandler);
        gp[eax] = this->read(0x303a3du, fs, 4);
        this->push(0x303a43u, gp[eax]);
        this->store(0x303a44u, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x303a51u, gp[ebp] + 0x10u, 4);
        this->s.xmm[0] = this->read_vector(0x303a54u, gp[eax] + 0x10u);
        this->s.xmm[1] = this->read_vector(0x303a58u, logic::globals::kNegateMask);
        gp[ecx] = gp[eax];
        gp[edx] = this->read(0x303a61u, gp[ecx], 4);
        this->store(0x303a63u, gp[esp] + 0x10u, 4, gp[edx]);
        gp[edx] = this->read(0x303a67u, gp[ecx] + 4u, 4);
        this->store(0x303a6au, gp[esp] + 0x14u, 4, gp[edx]);
        gp[edx] = this->read(0x303a6eu, gp[ecx] + 8u, 4);
        gp[ecx] = this->read(0x303a71u, gp[ecx] + 0xcu, 4);
        this->store(0x303a74u, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = this->read(0x303a78u, gp[eax] + 0x20u, 4);
        this->store(0x303a7bu, gp[esp] + 0x1cu, 4, gp[ecx]);
        gp[ecx] = this->read(0x303a7fu, gp[eax] + 0x24u, 4);
        this->store(0x303a82u, gp[esp] + 0x30u, 4, gp[edx]);
        gp[edx] = this->read(0x303a86u, gp[ebp] + 0x14u, 4);
        this->store(0x303a89u, gp[esp] + 0x34u, 4, gp[ecx]);
        this->s.xmm[2] = this->s.xmm[0];
        gp[ecx] = logic::kSwappedCollectorVtable;
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[1]);
        this->store_vector(0x303a98u, gp[esp] + 0x20u, this->s.xmm[2]);
        this->store(0x303a9du, gp[esp] + 0x44u, 4, logic::kEarlyOutFltMax);
        this->store(0x303aa5u, gp[esp] + 0x40u, 4, gp[ecx]);
        this->store_vector(0x303aa9u, gp[esp] + 0x50u, this->s.xmm[0]);
        this->store(0x303aaeu, gp[esp] + 0x60u, 4, gp[edx]);
        gp[eax] = this->read(0x303ab2u, gp[ebp] + 0x18u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x303ab7u, gp[esp] + 0xacu, 4, 0u);
        return !flags.zf;
    }

    void prepare_with_start_collector() {
        auto &gp = this->gp;
        this->store(0x303ac4u, gp[esp] + 0x74u, 4, logic::kEarlyOutFltMax);
        this->store(0x303accu, gp[esp] + 0x70u, 4, gp[ecx]);
        this->store_vector(0x303ad0u, gp[esp] + 0x80u, this->s.xmm[0]);
        this->store(0x303ad8u, gp[esp] + 0x90u, 4, gp[eax]);
        gp[eax] = this->read(0x303adfu, gp[ebp] + 8u, 4);
        gp[ecx] = this->read(0x303ae2u, gp[eax] + 8u, 4);
        gp[edx] = this->read(0x303ae5u, gp[eax], 4);
        this->store(0x303ae7u, gp[esp] + 8u, 4, gp[ecx]);
        this->store(0x303aebu, gp[esp] + 0xcu, 4, gp[eax]);
        gp[ecx] = this->read(0x303aefu, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x303af2u, gp[eax] + 4u, 4);
        this->store(0x303af5u, gp[esp], 4, gp[ecx]);
        gp[ecx] = gp[esp] + 0x70u;
        this->push(0x303afcu, gp[ecx]);
        gp[edx] = gp[esp] + 0x44u;
        this->push(0x303b01u, gp[edx]);
        gp[edx] = this->read(0x303b02u, gp[ebp] + 0xcu, 4);
        this->store(0x303b05u, gp[esp] + 0xcu, 4, gp[eax]);
        gp[eax] = gp[esp] + 0x18u;
        this->push(0x303b0du, gp[eax]);
        gp[ecx] = gp[esp] + 0xcu;
        this->push(0x303b12u, gp[ecx]);
        this->store(0x303b13u, gp[esp] + 0xbcu, 1, 1u);
        this->push(0x303b1bu, gp[edx]);
    }

    void prepare_without_start_collector() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x303b1eu, gp[ebp] + 8u, 4);
        gp[ecx] = this->read(0x303b21u, gp[eax] + 8u, 4);
        gp[edx] = this->read(0x303b24u, gp[eax], 4);
        this->store(0x303b26u, gp[esp] + 8u, 4, gp[ecx]);
        this->store(0x303b2au, gp[esp] + 0xcu, 4, gp[eax]);
        gp[ecx] = this->read(0x303b2eu, gp[edx] + 0xcu, 4);
        gp[eax] = this->read(0x303b31u, gp[eax] + 4u, 4);
        this->push(0x303b34u, 0u);
        this->store(0x303b36u, gp[esp] + 4u, 4, gp[ecx]);
        gp[ecx] = gp[esp] + 0x44u;
        this->push(0x303b3eu, gp[ecx]);
        gp[ecx] = this->read(0x303b3fu, gp[ebp] + 0xcu, 4);
        gp[edx] = gp[esp] + 0x18u;
        this->store(0x303b46u, gp[esp] + 0xcu, 4, gp[eax]);
        this->push(0x303b4au, gp[edx]);
        gp[eax] = gp[esp] + 0xcu;
        this->push(0x303b4fu, gp[eax]);
        this->push(0x303b50u, gp[ecx]);
    }

    void invoke_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;
        this->call(0x303b51u, 0x303b56u, logic::kTarget, callee);
        gp[ecx] = this->read(0x303b56u, gp[esp] + 0xb8u, 4);
        gp[esp] = flags.plus(gp[esp], 0x14u, 4);
        this->store(0x303b60u, fs, 4, gp[ecx]);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x303b69u);
        this->ret(0x303b6au, 0u);
        this->publish(0x303b6au);
    }

    void run() {
        const auto outcome = logic::collision_query_linear_cast_swap_wrapper_2f4690::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x303a30u, 0x303b6au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_linear_cast_swap_wrapper_2f4690_detail
