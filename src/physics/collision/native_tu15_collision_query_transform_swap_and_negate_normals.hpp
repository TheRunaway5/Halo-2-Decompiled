#pragma once
// Boundary adapter for Havok swapped-body closest-points wrapper, 2F7480.
// ABI: __thiscall(this=ECX, bodyA, bodyB, input, output), RET 16.
#include "physics/collision/native_tu15_collision_query_transform_swap_and_negate_normals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_collision_query_transform_swap_and_negate_normals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_transform_swap_and_negate_normals;
using Outcome = logic::collision_query_transform_swap_and_negate_normals::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_TRANSFORM_SWAP_AND_NEGATE_NORMALS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_TRANSFORM_SWAP_AND_NEGATE_NORMALS");
    return v;
}
enum Branch : unsigned {
    no_new_contacts,
    negated_contacts,
    branch_count,
};
static_assert(unsigned(Outcome::negated_contacts) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query transform swap and negate normals"}; return v; }

template<class State, class Callee>
struct Adapter : Port<State> {
    Callee &callee;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Callee &fn)
        : Port<State>(s, c, t, {}), callee(fn) {}

    void prologue_and_invoke() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2f7480u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[edx] = this->read(0x2f7489u, gp[ebp] + 0x10u, 4);
        this->push(0x2f748cu, gp[esi]);
        this->push(0x2f748du, gp[edi]);
        gp[edi] = this->read(0x2f748eu, gp[ebp] + 0x14u, 4);
        gp[eax] = this->read(0x2f7491u, gp[edi], 4);
        gp[esi] = this->read(0x2f7493u, gp[eax] + 4u, 4);
        gp[eax] = this->read(0x2f7496u, gp[ebp] + 8u, 4);
        this->push(0x2f7499u, gp[edi]);
        this->push(0x2f749au, gp[edx]);
        gp[edx] = this->read(0x2f749bu, gp[ebp] + 0xcu, 4);
        this->push(0x2f749eu, gp[eax]);
        this->push(0x2f749fu, gp[edx]);
        this->call(0x2f74a0u, 0x2f74a5u, logic::kTarget, callee);
    }

    bool has_new_contacts() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f74a5u, gp[edi], 4);
        flags.minus(gp[esi], this->read(0x2f74a7u, gp[eax] + 4u, 4), 4);
        return flags.sf != flags.of;
    }

    void negate_new_normals() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = gp[esi] + gp[esi] * 2u;
        gp[ecx] = flags.shift(gp[ecx], 4u, 4);
        for (;;) {
            gp[eax] = this->read(0x2f74b2u, gp[eax], 4);
            this->s.xmm[1] = this->read_vector(0x2f74b4u, logic::kNormalOffset + gp[eax] + gp[ecx]);
            this->s.xmm[0] = this->read_vector(0x2f74b9u, logic::globals::kNormalNegateMask);
            gp[eax] = logic::kNormalOffset + gp[eax] + gp[ecx];
            this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[0]);
            this->store_vector(0x2f74c7u, gp[eax], this->s.xmm[1]);
            gp[eax] = this->read(0x2f74cau, gp[edi], 4);
            gp[edx] = this->read(0x2f74ccu, gp[eax] + 4u, 4);
            gp[esi] = flags.increment(gp[esi], 4, false);
            gp[ecx] = flags.plus(gp[ecx], logic::kContactStride, 4);
            flags.minus(gp[esi], gp[edx], 4);
            if (flags.sf == flags.of) break;
        }
    }

    void epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2f74d7u);
        gp[esi] = this->pop(0x2f74d8u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f74dbu);
        this->ret(0x2f74dcu, 16u);
        this->publish(0x2f74dcu);
    }

    void run() {
        const auto outcome = logic::collision_query_transform_swap_and_negate_normals::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Callee>
inline bool bridge(State &s, Reference reference, Callee callee) {
    return run_owner(
        s, 0x2f7480u, 0x2f74dcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Callee>{v, c, t, callee}; });
}
} // namespace halo2::native_collision_query_transform_swap_and_negate_normals_detail
