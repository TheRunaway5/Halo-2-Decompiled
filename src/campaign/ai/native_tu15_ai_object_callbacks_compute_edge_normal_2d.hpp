#pragma once
// Boundary adapter for pathfinding cover edge 2D normal computation, 2A7450.
#include "campaign/ai/native_tu15_ai_object_callbacks_compute_edge_normal_2d_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_compute_edge_normal_2d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
namespace logic = halo2::native_ai_object_callbacks_compute_edge_normal_2d;
using Access = logic::ai_object_callbacks_compute_edge_normal_2d::Access;
using Outcome = logic::ai_object_callbacks_compute_edge_normal_2d::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_COMPUTE_EDGE_NORMAL_2D"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_COMPUTE_EDGE_NORMAL_2D"); return v; }
enum Branch : unsigned { degenerate, normalized, branch_count };
static_assert(unsigned(Outcome::normalized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks compute edge normal 2d"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2a7454u, 0x2a745cu, 0x2a745fu, 0x2a7463u, 0x2a7469u, 0x2a746eu,
    0x2a747au, 0x2a747fu, 0x2a7488u, 0x2a7498u, 0x2a749du, 0x2a74a7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::min_eps_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t out_ptr() const { return this->gp[eax]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::pf_edges_r || a == Access::pf_verts_r) this->gp[edx] = v;
        else if (a == Access::edge_v1_r) this->gp[esi] = v & 0xffffu;
        else if (a == Access::edge_v0_r) this->gp[ecx] = v & 0xffffu;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_save() {
        this->push(0x2a7450u, this->gp[ebx]);
        this->push(0x2a7451u, this->gp[esi]);
        this->gp[esi] = this->gp[edx];
        return this->gp[esi];
    }
    std::uint32_t compute_edge_ptr(std::uint32_t edges) {
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], edges, 4);
        return this->gp[ecx];
    }
    std::uint32_t v1_off(std::uint16_t v1) {
        this->gp[esi] = std::uint32_t(v1) + std::uint32_t(v1) * 2u;
        return this->gp[esi] * 4u;
    }
    std::uint32_t save_v1_and_v0_off(std::uint32_t verts, std::uint32_t v1o, std::uint16_t v0) {
        this->gp[esi] = verts + v1o;
        this->gp[ecx] = std::uint32_t(v0) + std::uint32_t(v0) * 2u;
        return this->gp[ecx] * 4u;
    }
    void compute_delta_and_save_v0(std::uint32_t verts, std::uint32_t v0o,
                                   std::uint32_t v1x, std::uint32_t v1y, std::uint32_t v0x, std::uint32_t v0y) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(v1x), from_bits(v0x));
        this->s.xmm[1] = ordered_difference_ss(from_bits(v1y), from_bits(v0y));
        this->gp[ecx] = verts + v0o;
    }
    void prepare_neg_dx_and_zero_bl() {
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[0]);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | this->flags.logic(0u, 1);
    }
    void call_normalize() {
        this->call_routed(route, 0x2a74a2u, 0x2a74a7u, logic::kNormalizeVectorTarget);
    }
    bool check_norm_and_finish(std::uint32_t eps) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(eps), false);
        const bool ok = !this->flags.cf && !this->flags.zf;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (ok ? 1u : (this->gp[ebx] & 0xffu));
        this->gp[esi] = this->pop(0x2a74b4u);
        this->gp[ebx] = this->pop(0x2a74b5u);
        this->ret(0x2a74b6u, 0u);
        this->publish(0x2a74b6u);
        return ok;
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_compute_edge_normal_2d::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2a7450u, 0x2a74b6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ai_object_callbacks_compute_edge_normal_2d_detail
