#pragma once
// Boundary adapter for AI cover combat-range scoring callback, 269BF0.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_combat_range_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_cover_combat_range_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_cover_combat_range;
using Access = logic::ai_object_callbacks_score_cover_combat_range::Access;
using Outcome = logic::ai_object_callbacks_score_cover_combat_range::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_COVER_COMBAT_RANGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_COMBAT_RANGE"); return v; }
enum Branch : unsigned { inactive_ctx, null_pos_bonus, scored_pos, branch_count };
static_assert(unsigned(Outcome::scored_pos) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score cover combat range"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x269bf0u, 0x269bf4u, 0x269bfcu, 0x269c0au, 0x269c12u, 0x269c1au, 0x269c27u,
    0x269c36u, 0x269c3eu, 0x269c52u, 0x269c5cu, 0x269c60u, 0x269c67u, 0x269c6du,
    0x269c77u, 0x269c7fu, 0x269c84u, 0x269c92u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_act_ret_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_ctx_r) this->gp[edx] = v;
        else if (a == Access::ctx_flag618_r || a == Access::pos_act_ret_r) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == Access::arg_pos_r) this->gp[eax] = v;
        else if (a == Access::ctx_flag14_r) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_nz_al(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_cl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool is_nz_eax(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    std::uint32_t add_f32_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(a), from_bits(b));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    int classify_type(std::uint16_t pt) {
        this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(pt)));
        this->gp[ecx] = this->flags.minus(this->gp[ecx], 0u, 4);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        if (this->flags.zf) return 0;
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        if (this->flags.zf) return 1;
        return 2;
    }
    bool diff_gt_zero(std::uint32_t rng, std::uint32_t sub) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(rng), from_bits(sub));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }
    bool dsq_gt_sq(std::uint32_t dsq) {
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[0] = from_bits(dsq);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm1(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    std::uint32_t add_xmm1_to_sc(std::uint32_t sc) {
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], from_bits(sc));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void finish_ret_one_early() { this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u; this->ret(0x269c24u, 12u); this->publish(0x269c24u); }
    void finish_ret_one() { this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u; this->ret(0x269c8fu, 12u); this->publish(0x269c8fu); }
    void finish_ret_pos() { this->ret(0x269c95u, 12u); this->publish(0x269c95u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_cover_combat_range::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x269bf0u, 0x269c95u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_cover_combat_range_detail
