#pragma once
// Boundary adapter for AI firing position enemy-proximity scoring, 268AE0.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_enemy_proximity_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_positions_by_enemy_proximity_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_positions_by_enemy_proximity;
using Access = logic::ai_object_callbacks_score_positions_by_enemy_proximity::Access;
using Outcome = logic::ai_object_callbacks_score_positions_by_enemy_proximity::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_ENEMY_PROXIMITY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_ENEMY_PROXIMITY"); return v; }
enum Branch : unsigned { skipped, scored_positions, branch_count };
static_assert(unsigned(Outcome::scored_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score positions by enemy proximity"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268ae0u, 0x268ae4u, 0x268af2u, 0x268b06u, 0x268b14u, 0x268b18u, 0x268b20u,
    0x268b28u, 0x268b30u, 0x268b38u, 0x268b46u, 0x268b4cu, 0x268b51u, 0x268b59u,
    0x268b6au, 0x268b6eu, 0x268b74u, 0x268b90u, 0x268b95u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_score_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_ctx_r) this->gp[edx] = v;
        else if (a == Access::ctx_flag618_r) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == Access::arg_count_r) this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
        else if (a == Access::arg_arr_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_nz_al(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool cmp_nz_u8(std::uint8_t v) { this->flags.minus(v, 0u, 1); return !this->flags.zf; }
    bool init_zero_and_gt_zero(std::uint32_t cr1) {
        this->s.xmm[0] = from_bits(cr1);
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool count_positive(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_loop(std::uint32_t arr, std::uint32_t ms, std::uint32_t ps, std::uint32_t one,
                            std::uint32_t half, std::uint32_t wt, std::uint16_t cnt) {
        this->s.xmm[6] = from_bits(ms);
        this->s.xmm[3] = from_bits(ps);
        this->s.xmm[1] = from_bits(one);
        this->s.xmm[4] = from_bits(half);
        this->s.xmm[5] = from_bits(wt);
        this->gp[eax] = this->flags.plus(arr, 0x2cu, 4);
        this->gp[ecx] = cnt;
        return this->gp[eax];
    }
    bool cmp_sentinel_gt(std::uint32_t d1) {
        this->flags.scalar_compare(this->s.xmm[6], from_bits(d1), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool compute_ratio_lt_half(std::uint32_t cr2, std::uint32_t d2) {
        this->s.xmm[7] = ordered_mul_ss(from_bits(cr2), this->s.xmm[3]);
        this->s.xmm[0] = _mm_div_ss(from_bits(d2), this->s.xmm[7]);
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void clamp_ratio_unit() {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[2];
        } else {
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[1];
        }
    }
    void set_xmm0_one() { this->s.xmm[0] = this->s.xmm[1]; }
    std::uint32_t mul_weight_add(std::uint32_t sc) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(sc));
        return xmm0_bits();
    }
    std::uint32_t step_loop(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, logic::kFiringPosStride, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->gp[eax];
    }
    bool loop_more() const { return !this->flags.zf; }
    void finish() { this->ret(0x268ba0u, 16u); this->publish(0x268ba0u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_positions_by_enemy_proximity::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x268ae0u, 0x268ba0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_positions_by_enemy_proximity_detail
