#pragma once
// Boundary adapter for AI firing position time-window scoring, 268490.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_firing_positions_by_time_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_firing_positions_by_time_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_firing_positions_by_time;
using Access = logic::ai_object_callbacks_score_firing_positions_by_time::Access;
using Outcome = logic::ai_object_callbacks_score_firing_positions_by_time::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_FIRING_POSITIONS_BY_TIME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_FIRING_POSITIONS_BY_TIME"); return v; }
enum Branch : unsigned { empty_count, scored_positions, branch_count };
static_assert(unsigned(Outcome::scored_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score firing positions by time"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268490u, 0x26849au, 0x26849eu, 0x2684a5u, 0x2684b4u, 0x2684bbu, 0x2684c3u,
    0x2684c8u, 0x2684ceu, 0x2684deu, 0x2684e7u, 0x2684f8u, 0x268501u,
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
        else if (a == Access::arg_ctx_r) this->gp[edx] = v;
        else if (a == Access::pos_active_r) this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool count_positive(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_loop(std::uint32_t arr, std::uint32_t bonus, std::uint16_t cnt) {
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[3] = from_bits(bonus);
        this->gp[eax] = this->flags.plus(arr, 0x28u, 4);
        this->gp[ecx] = cnt;
        this->push(0x2684b3u, this->gp[ebx]);
        return this->gp[eax];
    }
    bool is_nonzero_bl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool time_le_tmin(std::uint32_t ct, std::uint32_t tmin) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(ct));
        this->flags.scalar_compare(this->s.xmm[0], from_bits(tmin), false);
        return this->flags.cf || this->flags.zf;
    }
    bool time_le_tmax(std::uint32_t tmax) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(tmax), false);
        return this->flags.cf || this->flags.zf;
    }
    bool window_gt_zero(std::uint32_t cw) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(cw));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        this->s.xmm[2] = this->s.xmm[1];
        return this->flags.cf;
    }
    bool window_le_tmin(std::uint32_t tmin) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(tmin), false);
        return this->flags.cf || this->flags.zf;
    }
    void compute_partial_bonus(std::uint32_t tmin) {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], from_bits(tmin));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[2] = this->s.xmm[0];
    }
    void set_full_bonus() { this->s.xmm[2] = this->s.xmm[3]; }
    std::uint32_t add_score(std::uint32_t sc) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(sc), this->s.xmm[2]);
        return xmm0_bits();
    }
    std::uint32_t step_loop(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, logic::kFiringPosStride, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->gp[eax];
    }
    bool loop_more() const { return !this->flags.zf; }
    void finish_loop() {
        this->gp[ebx] = this->pop(0x26850cu);
        this->ret(0x26850du, 16u);
        this->publish(0x26850du);
    }
    void finish_early() {
        this->ret(0x26850du, 16u);
        this->publish(0x26850du);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_firing_positions_by_time::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x268490u, 0x26850du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_firing_positions_by_time_detail
