#pragma once
// Boundary adapter for portal visibility node allocator, 175A10
// (native_tu15_light_portal_alloc_node_systems.hpp).
// ABI: custom register + stdcall (EAX=pool, EBX=src state, [ESP+4]=u16 key, [ESP+8]=u32 flags), RET 8.
// HALO2_REFERENCE_LIGHT_PORTAL_ALLOC_NODE=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_ALLOC_NODE=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_alloc_node_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_alloc_node_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_alloc_node;
using Outcome = logic::light_portal_alloc_node::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_ALLOC_NODE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_ALLOC_NODE");
    return v;
}
enum Branch : unsigned { empty_vertices, with_vertices, branch_count };
static_assert(unsigned(Outcome::with_vertices) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal alloc node"}; return v; }

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    void init_node_header() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x175a10u, gp[ebp]);
        gp[ebp] = this->read(0x175a11u, gp[eax], 4);
        gp[edx] = sign_extend16(gp[ebp]);
        gp[edx] = flags.product(gp[edx], logic::kNodeStride);
        gp[edx] = logic::kNodesBaseOffset + gp[edx] + gp[eax];
        gp[ecx] = 1u + gp[ebp];
        this->store(0x175a20u, gp[eax], 4, gp[ecx]);
        gp[ecx] = this->read(0x175a22u, 0xcu + gp[esp], 4);
        this->store(0x175a26u, gp[edx], 4, gp[ecx]);
        gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
        this->store(0x175a2bu, 4u + gp[edx], 2, gp[ecx] & 0xffffu);
        this->store(0x175a2fu, 6u + gp[edx], 2, gp[ecx] & 0xffffu);
        this->store(0x175a33u, 0xau + gp[edx], 2, gp[ecx] & 0xffffu);
        this->store(0x175a37u, 0x28u + gp[edx], 4, gp[ecx]);
        set_low_word(gp[ecx], this->read(0x175a3au, 8u + gp[esp], 2));
        this->store(0x175a3fu, 8u + gp[edx], 2, gp[ecx] & 0xffffu);
        this->push(0x175a43u, gp[esi]);
        this->push(0x175a44u, gp[edi]);
        gp[ecx] = logic::kSrcHeaderOffset + gp[ebx];
        gp[edi] = this->read(0x175a4bu, gp[ecx], 4);
        gp[esi] = 0xcu + gp[edx];
        this->store(0x175a50u, gp[esi], 4, gp[edi]);
        gp[edi] = this->read(0x175a52u, 4u + gp[ecx], 4);
        this->store(0x175a55u, 4u + gp[esi], 4, gp[edi]);
        gp[edi] = this->read(0x175a58u, 8u + gp[ecx], 4);
        this->store(0x175a5bu, 8u + gp[esi], 4, gp[edi]);
        gp[ecx] = this->read(0x175a5eu, 0xcu + gp[ecx], 4);
        this->store(0x175a61u, 0xcu + gp[esi], 4, gp[ecx]);
    }

    bool copy_polygon_vertices() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x175a64u, logic::kVertexCountPoolOffset + gp[eax], 4);
        gp[esi] = this->read(0x175a6au, logic::kSrcVertCountOffset + gp[ebx], 4);
        gp[esi] = flags.plus(gp[esi], gp[ecx], 4);
        gp[edi] = logic::kVertexArenaOffset + gp[eax] + gp[ecx] * 8u;
        this->store(0x175a79u, logic::kVertexCountPoolOffset + gp[eax], 4, gp[esi]);
        this->store(0x175a7fu, 0x20u + gp[edx], 4, gp[edi]);
        gp[ecx] = this->read(0x175a82u, logic::kSrcVertCountOffset + gp[ebx], 4);
        const bool has_verts = gp[ecx] != 0u;
        gp[ecx] = flags.shift(gp[ecx], 3u, 4);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        gp[eax] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        gp[esi] = logic::kSrcVertsOffset + gp[ebx];
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x175a99u, gp[esi], 4);
            this->store(0x175a99u, gp[edi], 4, x);
            gp[esi] += d4;
            gp[edi] += d4;
            --gp[ecx];
        }
        gp[ecx] = flags.logic(gp[eax] & 3u, 4);
        const std::uint32_t d1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x175aa0u, gp[esi], 1);
            this->store(0x175aa0u, gp[edi], 1, x);
            gp[esi] += d1;
            gp[edi] += d1;
            --gp[ecx];
        }
        return has_verts;
    }

    void zero_trailing_state_and_finish() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_word(gp[ecx], this->read(0x175aa2u, logic::kSrcVertCountOffset + gp[ebx], 2));
        this->store(0x175aa9u, 0x1cu + gp[edx], 2, gp[ecx] & 0xffffu);
        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kZeroDwordCount;
        gp[edi] = 0x2cu + gp[edx];
        this->store(0x175ab7u, 0x24u + gp[edx], 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])));
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            this->store(0x175abcu, gp[edi], 4, gp[eax]);
            gp[edi] += d4;
            --gp[ecx];
        }
        gp[edi] = this->pop(0x175abeu);
        gp[esi] = this->pop(0x175abfu);
        set_low_word(gp[eax], gp[ebp]);
        gp[ebp] = this->pop(0x175ac3u);
    }

    void run() {
        const auto outcome = logic::light_portal_alloc_node::allocate(*this);
        this->reached(unsigned(outcome));
        this->ret(0x175ac4u, 8u);
        this->publish(0x175ac4u);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x175a10u, 0x175ac4u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_alloc_node_detail
