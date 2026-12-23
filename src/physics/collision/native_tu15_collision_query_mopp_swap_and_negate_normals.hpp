#pragma once
// Boundary adapter for Havok swapped-body closest-points wrapper, 304AC0.
// ABI: __thiscall(this=ECX, bodyA, bodyB, input, output), RET 16.
#include "physics/collision/native_tu15_collision_query_mopp_swap_and_negate_normals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_mopp_swap_and_negate_normals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_mopp_swap_and_negate_normals;
using Outcome = logic::collision_query_mopp_swap_and_negate_normals::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_MOPP_SWAP_AND_NEGATE_NORMALS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_MOPP_SWAP_AND_NEGATE_NORMALS");
    return v;
}
enum Branch : unsigned {
    no_new_contacts,
    negated_contacts,
    branch_count,
};
static_assert(unsigned(Outcome::negated_contacts) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query MOPP swap and negate normals"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void prologue_and_invoke() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x304ac0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[edx] = this->read(0x304ac9u, gp[ebp] + 0x10u, 4);
        this->push(0x304accu, gp[esi]);
        this->push(0x304acdu, gp[edi]);
        gp[edi] = this->read(0x304aceu, gp[ebp] + 0x14u, 4);
        gp[eax] = this->read(0x304ad1u, gp[edi], 4);
        gp[esi] = this->read(0x304ad3u, gp[eax] + 4u, 4);
        gp[eax] = this->read(0x304ad6u, gp[ebp] + 8u, 4);
        this->push(0x304ad9u, gp[edi]);
        this->push(0x304adau, gp[edx]);
        gp[edx] = this->read(0x304adbu, gp[ebp] + 0xcu, 4);
        this->push(0x304adeu, gp[eax]);
        this->push(0x304adfu, gp[edx]);
        this->call_routed(callee, 0x304ae0u, 0x304ae5u, logic::kTarget);
    }

    bool has_new_contacts() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x304ae5u, gp[edi], 4);
        flags.minus(gp[esi], this->read(0x304ae7u, gp[eax] + 4u, 4), 4);
        return flags.sf != flags.of;
    }

    void negate_new_normals() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = gp[esi] + gp[esi] * 2u;
        gp[ecx] = flags.shift(gp[ecx], 4u, 4);
        for (;;) {
            gp[eax] = this->read(0x304af2u, gp[eax], 4);
            this->s.xmm[1] = this->read_vector(0x304af4u, logic::kNormalOffset + gp[eax] + gp[ecx]);
            this->s.xmm[0] = this->read_vector(0x304af9u, logic::globals::kNormalNegateMask);
            gp[eax] = logic::kNormalOffset + gp[eax] + gp[ecx];
            this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[0]);
            this->store_vector(0x304b07u, gp[eax], this->s.xmm[1]);
            gp[eax] = this->read(0x304b0au, gp[edi], 4);
            gp[edx] = this->read(0x304b0cu, gp[eax] + 4u, 4);
            gp[esi] = flags.increment(gp[esi], 4, false);
            gp[ecx] = flags.plus(gp[ecx], logic::kContactStride, 4);
            flags.minus(gp[esi], gp[edx], 4);
            if (flags.sf == flags.of) break;
        }
    }

    void epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x304b17u);
        gp[esi] = this->pop(0x304b18u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x304b1bu);
        this->ret(0x304b1cu, 16u);
        this->publish(0x304b1cu);
    }

    void run() {
        const auto outcome = logic::collision_query_mopp_swap_and_negate_normals::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x304ac0u, 0x304b1cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_mopp_swap_and_negate_normals_detail
