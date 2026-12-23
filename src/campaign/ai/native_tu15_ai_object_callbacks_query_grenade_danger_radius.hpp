#pragma once
// Boundary adapter for AI grenade/vehicle danger radius query, 1B92D0.
#include "campaign/ai/native_tu15_ai_object_callbacks_query_grenade_danger_radius_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_query_grenade_danger_radius_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_query_grenade_danger_radius;
using Access = logic::ai_object_callbacks_query_grenade_danger_radius::Access;
using Outcome = logic::ai_object_callbacks_query_grenade_danger_radius::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_QUERY_GRENADE_DANGER_RADIUS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_QUERY_GRENADE_DANGER_RADIUS"); return v; }
enum Branch : unsigned { default_radius, reduced_radius, branch_count };
static_assert(unsigned(Outcome::reduced_radius) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks query grenade danger radius"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1b92d0u, 0x1b92d9u, 0x1b92dfu, 0x1b92eau, 0x1b92f1u, 0x1b92fau,
    0x1b9300u, 0x1b930fu, 0x1b9318u, 0x1b9325u, 0x1b932du, 0x1b9335u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_scaled_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::obj_hdr_ptr_r || a == Access::obj_data_ptr_r || a == Access::obj_datum_ptr_r ||
            a == Access::actor_hdr_ptr_r || a == Access::actor_data_ptr_r) {
            this->gp[edi] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void init_default_and_push_edi(std::uint32_t def_r) {
        this->s.xmm[0] = from_bits(def_r);
        this->push(0x1b92d8u, this->gp[edi]);
    }
    std::uint32_t compute_obj_off() {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    bool set_eax_neg1_and_is_neg1_u16(std::uint16_t vidx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->flags.minus(vidx, this->gp[eax] & 0xffffu, 2);
        return this->flags.zf;
    }
    std::uint32_t compute_actor_off() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kActorStride);
        return this->gp[ecx];
    }
    bool is_neg1_u32(std::uint32_t v) {
        this->flags.minus(v, this->gp[eax], 4);
        return this->flags.zf;
    }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    std::uint32_t out_rad_ptr_and_pop_edi() {
        this->flags.logic(this->gp[edx] & this->gp[edx], 4);
        this->gp[edi] = this->pop(0x1b9322u);
        return this->flags.zf ? 0u : this->gp[edx];
    }
    std::uint32_t out_scaled_ptr() {
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->flags.zf ? 0u : this->gp[esi];
    }
    std::uint32_t mul_xmm0(std::uint32_t fac) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(fac));
        return xmm0_bits();
    }
    void finish() {
        this->ret(0x1b9339u, 0u);
        this->publish(0x1b9339u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_query_grenade_danger_radius::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1b92d0u, 0x1b9339u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_query_grenade_danger_radius_detail
