#pragma once
// Boundary adapter for AI firing position openness scoring, 268A70.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_openness_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_positions_by_openness_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_positions_by_openness;
using Access = logic::ai_object_callbacks_score_positions_by_openness::Access;
using Outcome = logic::ai_object_callbacks_score_positions_by_openness::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_OPENNESS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_OPENNESS"); return v; }
enum Branch : unsigned { empty_count, scored_positions, branch_count };
static_assert(unsigned(Outcome::scored_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score positions by openness"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268a70u, 0x268a7au, 0x268a7eu, 0x268a86u, 0x268a8eu, 0x268aa0u, 0x268aa7u, 0x268ac3u, 0x268ac7u,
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
        if (a == Access::arg_count_r) this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
        else if (a == Access::arg_arr_r) this->gp[eax] = v;
        else if (a == Access::pos_active_r) this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool count_positive(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_loop(std::uint32_t arr, std::uint32_t sc, std::uint32_t one, std::uint32_t wt, std::uint16_t cnt) {
        this->s.xmm[2] = from_bits(sc);
        this->s.xmm[3] = from_bits(one);
        this->s.xmm[4] = from_bits(wt);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->gp[eax] = this->flags.plus(arr, 0x54u, 4);
        this->gp[ecx] = cnt;
        return this->gp[eax];
    }
    bool is_nz_dl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    std::uint32_t score_and_add(std::uint32_t op, std::uint32_t prev) {
        this->s.xmm[5] = ordered_mul_ss(from_bits(op), this->s.xmm[2]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[5]);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[1];
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(prev));
        return xmm0_bits();
    }
    std::uint32_t step_loop(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, logic::kFiringPosStride, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->gp[eax];
    }
    bool loop_more() const { return !this->flags.zf; }
    void finish() { this->ret(0x268ad1u, 16u); this->publish(0x268ad1u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_positions_by_openness::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x268a70u, 0x268ad1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_positions_by_openness_detail
